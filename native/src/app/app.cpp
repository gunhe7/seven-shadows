// 게임 코드에 내놓는 프로그램의 일 (globalThis.nativeApp)
#include "app.hpp"
#include "../host/host.hpp"
#include "../net/care.hpp"
#include "../net/net.hpp"
#include "../ui/window.hpp"

namespace App {
static std::optional<Care::News> news;
static std::shared_ptr<Web::Flow> flow;
/** 새 버전이 있으면 {version, notes, size, altered}, 없으면 null */
static Later<void> ask(Keep done) {
  news = co_await Care::ask(home());
  V out = nullptr;
  if (news) {
    V notes = arr();
    for (const string &s : news->notes) R(notes)->v.push_back(V(s));
    out = obj({{A_version, V(news->version)}, {A_notes, notes}, {A_size, V(news->size)}, {A_altered, V(news->altered)}});
  }
  settle(static_cast<Promise *>(done.get().c()), out), Web::flush();
}
static Later<void> take(Keep done) {
  flow = std::make_shared<Web::Flow>();
  const bool ok = news && co_await Care::take(home(), *news, flow);
  settle(static_cast<Promise *>(done.get().c()), V(ok)), Web::flush();
}
void open(const char *trial) {
  offer("nativeApp", obj({
    {A_version, V(Care::VERSION)},
    {A_wide, fn([](const A &) -> V { return wide; })},
    {A_full, fn([](const A &a) -> V { full(truthy(a[0])); return V(); })},
    {A_quit, fn([](const A &) -> V { quit(); return V(); })},
    {A_again, fn([](const A &) -> V { again(); return V(); })},
    {A_link, fn([](const A &a) -> V { link(str(a[0])); return V(); })},
    {A_news, fn([trial](const A &) -> V { V out; Web::promised(out); if (Web::sealed && !trial) return resolved(nullptr); ask(out); return out; })},
    {A_take, fn([](const A &) -> V { V out; Web::promised(out); take(out); return out; })},
    {A_got, fn([](const A &) -> V { return flow ? V((double)flow->got) : V(0); })}, // 지금까지 받은 바이트
    {A_halt, fn([](const A &) -> V { if (flow) flow->stop = true; return V(); })},
  }));
}
} // namespace App
