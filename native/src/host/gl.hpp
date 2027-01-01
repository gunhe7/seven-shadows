// C++ 로 적은 3D 장면(cpp/)을 프로그램에 잇는 자리
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Web {
struct Scene {
  using Fn = std::function<double(const double *)>;
  std::string name; // 웹에서 부르는 파일의 이름 (board3d.wasm)
  const char *room; // 전역 변수들을 모아 둔 칸
  std::vector<std::pair<std::string, Fn>> list;
};
void addScene(Scene s);
/** 함수를 수의 줄로 부를 수 있게 싼다 */
template <class R, class... P, size_t... I> Scene::Fn boundAt(R (*f)(P...), std::index_sequence<I...>) {
  return [f]([[maybe_unused]] const double *v) -> double {
    if constexpr (std::is_void_v<R>) return f((P)v[I]...), 0;
    else if constexpr (std::is_pointer_v<R>) return (double)(uintptr_t)f((P)v[I]...);
    else return (double)f((P)v[I]...);
  };
}
template <class R, class... P> Scene::Fn bound(R (*f)(P...)) { return boundAt(f, std::index_sequence_for<P...>()); }
} // namespace Web
