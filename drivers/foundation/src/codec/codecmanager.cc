
#include "codecmanager.h"

#include <iostream>

#include "codec.h"
std::unordered_map<std::string, EncodeFunc> EncodeFuncMap;
std::unordered_map<std::string, DecodeFunc> DecodeFuncMap;

extern struct CodecMapInitializer CodecMapInitl_;

EncodeFunc GetEncode(const std::string &name) {
  try {
    return EncodeFuncMap.at(name);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
  }
  return nullptr;
}

DecodeFunc GetDecode(const std::string &name) {
  try {
    return DecodeFuncMap.at(name);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
  }
  return nullptr;
}