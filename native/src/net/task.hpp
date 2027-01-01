// 기다렸다 이어서 하는 일. 자바스크립트의 async / await 를 C++20 의 코루틴으로 옮긴 것이다
// 모든 일은 게임의 한 가닥(thread)에서만 이어진다. 다른 가닥에서 끝난 일은 Jobs::fromAfar 로 넘겨받는다
#pragma once
#include <coroutine>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

/** 까닭이 있는 실패. type 은 화면에 보일 문장을 고르는 데 쓴다 */
struct Fail : std::runtime_error {
  std::string type, name; // name: 문장에 넣을 이름
  explicit Fail(std::string type, const std::string &text = "", std::string name = "") : std::runtime_error(text.empty() ? type : text), type(std::move(type)), name(std::move(name)) {}
};

namespace Jobs {
void soon(std::function<void()> f);    // 지금 하는 일이 끝나는 대로
void fromAfar(std::function<void()> f); // 다른 가닥에서 부른다
void drain();
extern void (*wake)(); // 쉬고 있는 게임을 깨운다
inline void (*slip)(const char *what) = nullptr; // 잘못된 일을 적어 두는 곳
/** 한 가지 일이 잘못돼도 게임은 이어진다 (브라우저도 그렇다). 까닭은 적어 둔다 */
template <class F> void safely(F &&f) { try { f(); } catch (const std::exception &e) { if (slip) slip(e.what()); } }
} // namespace Jobs

struct None {};
template <class T> struct Later {
  using V = std::conditional_t<std::is_void_v<T>, None, T>;
  struct Core { bool done = false; std::exception_ptr bad; std::optional<V> v; std::vector<std::function<void()>> then; };
  std::shared_ptr<Core> s = std::make_shared<Core>();

  bool done() const { return s->done; }
  void ok(V v) const { if (!s->done) s->v.emplace(std::move(v)), finish(); }
  void ok() const requires std::is_void_v<T> { ok(None{}); }
  void no(std::exception_ptr e) const { if (!s->done) s->bad = std::move(e), finish(); }
  void no(const Fail &e) const { no(std::make_exception_ptr(e)); }

  struct Wait {
    std::shared_ptr<Core> s;
    bool await_ready() const noexcept { return s->done; }
    void await_suspend(std::coroutine_handle<> h) { s->then.push_back([h] { h.resume(); }); }
    T await_resume() { if (s->bad) std::rethrow_exception(s->bad); if constexpr (!std::is_void_v<T>) return *s->v; }
  };
  Wait operator co_await() const { return {s}; }

  struct Base {
    Later out;
    Later get_return_object() { return out; }
    std::suspend_never initial_suspend() noexcept { return {}; }
    std::suspend_never final_suspend() noexcept { return {}; }
    void unhandled_exception() { out.no(std::current_exception()); }
  };
  struct Gives : Base { void return_value(V v) { this->out.ok(std::move(v)); } };
  struct Ends : Base { void return_void() { this->out.ok(None{}); } };
  using promise_type = std::conditional_t<std::is_void_v<T>, Ends, Gives>;

private:
  void finish() const { s->done = true; auto list = std::move(s->then); s->then.clear(); for (auto &f : list) Jobs::soon(std::move(f)); }
};
Later<void> wait(double ms);
