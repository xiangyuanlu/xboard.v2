#pragma once
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
namespace drivers {
namespace codec {

struct CodecParam {
  // 二进制BUF相对偏移量
  uint16_t offset;
  // 用于运算的数据长度
  uint16_t count;
  // 位解析时的偏移量
  uint16_t bitoffset;
  // 位解析的数量，多用于状态量，比如偏移量为9，数量为3表示从
  uint16_t bitcount;

  CodecParam() : offset(0), count(0), bitoffset(0), bitcount(0) {}
};
using IntDoubleString = std::variant<int64_t, double, std::string>;

/**
 * @brief 根据原始值含有语义的值，生成二进制数据
 *        函数原型为：int Encode(const std::variant<int, double, std::string>& value, const CodecParam& params, uint8_t*
 * buf);
 * @param value 输入的浮点、整型、字符串的原始值
 * @param params 生成二进制时所需的参数，每个编码函数独立解析
 * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
 * @return int 成功返回 XX TODO 失败返回XX TODO
 */
// using EncodeFunc = int (*)(const IntDoubleString &value, const CodecParam &param, uint8_t *buf);
using EncodeFunc = std::function<int(const IntDoubleString &value, const CodecParam &param, uint8_t *buf)>;
/**
 * @brief 根据原始二制，生成含有语义数据值
 *        函数原型为：int Decode(const uint8_t* buf, const CodecParam& params, std::variant<int, double, std::string>*
 * value);
 * @param buf 原始二进制，解析函数不对二进制进行合法性校验，外部保证原始数据的正确性
 * @param params 生成参数，，每个解码函数按需要解析
 * @param value 生成的语文值，目前支持整型、浮点型、字符型
 * @return int 成功返回 XX TODO 失败返回XX TODO
 */
// using DecodeFunc = int (*)(const uint8_t *buf, const CodecParam &param, IntDoubleString &value);
using DecodeFunc = std::function<int(const uint8_t *buf, const CodecParam &param, IntDoubleString &value)>;

class codecmanager {
 public:
  static codecmanager &GetInstance();
  EncodeFunc GetEncode(const std::string &name);
  DecodeFunc GetDecode(const std::string &name);

 private:
  std::unordered_map<std::string, std::function<EncodeFunc(
                                      const std::vector<std::string> &args)>>
      EncodeFuncMap;
  std::unordered_map<std::string, std::function<DecodeFunc(
                                      const std::vector<std::string> &args)>>
      DecodeFuncMap;

 private:
  codecmanager(/* args */);
  ~codecmanager();
  void Init();
};
// TODO:encode funcs should consider of input valuetype  IsInt() isFloat()

inline static uint8_t *PreOffset(const CodecParam &param, const uint8_t *buf, uint64_t &tmpVal);
inline static int64_t ToInt(const IntDoubleString &value);
inline static double ToFloat(const IntDoubleString &value);
inline static IntDoubleString JsonParser(const std::vector<std::string_view> &params, const uint8_t *buf,
                                         const int &size);

}  // namespace codec
}  // namespace drivers
