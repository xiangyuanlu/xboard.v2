#pragma once
#include <unordered_map>

#include "codec.h"
// 全局MAP，保存编解码函数名与函数实现
extern std::unordered_map<std::string, EncodeFunc> EncodeFuncMap;
extern std::unordered_map<std::string, DecodeFunc> DecodeFuncMap;

EncodeFunc GetEncode(const std::string &name);

DecodeFunc GetDecode(const std::string &name);
