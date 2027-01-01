// 인터넷 쪽 파일들이 함께 쓰는 작은 것들
#pragma once
#include "../ui/base.hpp"
#include "../ui/input.hpp"
#include "task.hpp"

using std::function;
using std::string_view;

inline double epoch() { return (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); } // Date.now()
double dice(); // 0 에서 1
inline void piece(string &o, string_view s) { o += s; }
inline void piece(string &o, const string &s) { o += s; }
inline void piece(string &o, const char *s) { o += s; }
inline void piece(string &o, char c) { o += c; }
template <class N> requires(std::is_arithmetic_v<N> && !std::is_same_v<N, bool>) void piece(string &o, N v) { char b[40]; if constexpr (std::is_integral_v<N>) o += std::to_string(v); else o.append(b, std::to_chars(b, b + 40, (double)v).ptr); }
template <class... A> string cat(const A &...a) { string o; (piece(o, a), ...); return o; }
