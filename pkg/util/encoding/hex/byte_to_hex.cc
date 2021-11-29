//
// Created by zhangyongchang on 2019/12/19.
//

#include "byte_to_hex.h"

namespace xbrother {
namespace util {

std::string ByteToHex(const std::vector<unsigned char> &data) {
  std::string str_hex;
  if (!data.empty()) {
    str_hex.reserve(data.size() * 2);
  }
  for (auto i:data) {
    str_hex.push_back(kByteHexTable[(i >> 4) & 0x0F]);
    str_hex.push_back(kByteHexTable[i & 0x0F]);
  }
  return str_hex;
}

std::string ByteToHexBlank(const std::vector<unsigned char> &data) {
  std::string str_hex;
  if (!data.empty()) {
    str_hex.reserve(data.size() * 3);
  }
  for (auto i:data) {
    str_hex.push_back(kByteHexTable[(i >> 4) & 0x0F]);
    str_hex.push_back(kByteHexTable[i & 0x0F]);
    str_hex.push_back(' ');
  }
  return str_hex;
}

char HexCharToChar(char c1, char c2) {
  unsigned short n1;
  unsigned short n2;

  if (c1 >= 'A') {
    n1 = (toupper(c1) - '0' - 7) * 16;
  } else {
    n1 = (c1 - '0') * 16;
  }

  if (c2 >= 'A') {
    n2 = (toupper(c2) - '0' - 7);
  } else {
    n2 = (c2 - '0');
  }

  return static_cast<char>(n1 + n2);
}

} // namespace util
} // namespace xbrother