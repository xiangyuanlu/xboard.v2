#pragma once
#include <string>
#include <unordered_map>
#include <vector>

namespace drivers {
namespace check {
#define CPH 0
#define CPL 1

/**
 * @brief 根据原始二制，生成校验值
 *        函数原型为：int Decode(const uint8_t *src, int srclen, bool bigendian,
 * std::vector<uint8_t> &buf);
 * @param src 原始二进制
 * @param srclen 输入长度
 * @param bigendian 布尔值判断大小端
 * @param buf 生成的校验码
 * @return int 成功返回 XX TODO 失败返回XX TODO
 */
using CheckFunc = int (*)(const uint8_t *src, int srclen, bool bigendian,
                          std::vector<uint8_t> &buf);
class CheckManager {
 public:
  void Init();
  CheckFunc GetCheckFunc(const std::string &name);

  static CheckManager &GetInstance();

 private:
  std::unordered_map<std::string, CheckFunc> checkFuncMap;

 private:
  CheckManager(/* args */);
  ~CheckManager();
};

}  // namespace check
}  // namespace drivers
