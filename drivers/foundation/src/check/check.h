#pragma once
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief 根据原始二制，生成校验值
 *        函数原型为：int Decode(const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf);
 * @param src 原始二进制
 * @param srclen 输入长度
 * @param bigendian 布尔值判断大小端
 * @param buf 生成的校验码
 * @return int 成功返回 XX TODO 失败返回XX TODO
 */

using CheckFunc = int (*)(const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf);

struct CheckMapInitializer {
  CheckMapInitializer();
};

CheckFunc GetCheckFunc(const std::string &name);