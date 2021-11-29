//
// Created by zhangyongchang on 2019/12/19.
//

#ifndef LIB_BYTE_TO_HEX_H
#define LIB_BYTE_TO_HEX_H

#include <string>
#include <vector>

namespace xbrother {
namespace util {
const char kByteHexTable[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

std::string ByteToHex(const std::vector<unsigned char> &data);

std::string ByteToHexBlank(const std::vector<unsigned char> &data);

char HexCharToChar(char c1, char c2);

} // namespace util
} // namespace xbrother
#endif //LIB_BYTE_TO_HEX_H
