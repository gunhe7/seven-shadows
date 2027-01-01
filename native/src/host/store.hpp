// 이 컴퓨터에 적어 두는 것 (웹의 localStorage)
#pragma once
#include <string>

namespace Web::Store {
void open(const std::wstring &path);
void save();
const std::string *get(const std::string &k);
void set(const std::string &k, const std::string &v), drop(const std::string &k);
} // namespace Web::Store
