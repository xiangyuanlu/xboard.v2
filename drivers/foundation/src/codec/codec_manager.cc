
#include "codec_manager.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
//#include <util.h>

#include <cstring>
#include <iostream>
#include <string_view>
namespace drivers {
namespace codec {
codecmanager &codecmanager::GetInstance() {
  static codecmanager codecmgr;
  return codecmgr;
}
codecmanager::codecmanager() { Init(); }
codecmanager::~codecmanager() {}

void codecmanager::Init() {
  EncodeFuncMap["UBInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 0) return -1;

      buf[0] = std::get<0>(value);
      return 0;
    };

    return bf;
  };
  EncodeFuncMap["UBInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 0) return -1;

      buf[0] = std::get<0>(value);
      buf[1] = std::get<0>(value) >> 8;
      return 0;
    };

    return bf;
  };
  EncodeFuncMap["UBInt24"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 0) return -1;

      buf[0] = std::get<0>(value);
      buf[1] = std::get<0>(value) >> 8;
      buf[2] = std::get<0>(value) >> 16;

      return 0;
    };

    return bf;
  };
  EncodeFuncMap["UBInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 0) return -1;

      buf[0] = std::get<0>(value);
      buf[1] = std::get<0>(value) >> 8;
      buf[2] = std::get<0>(value) >> 16;
      buf[3] = std::get<0>(value) >> 24;
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["UBInt8"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[0];
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["UBInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[0] << 8 | (int64_t)valBuffer[1];
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["Bit"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[0] & 1;
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["BitField"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int firstBit = -1;
    int secondBit = -1;
    std::cout << "args: " << &args << std::endl;
    std::cout << "firstBit1: " << &firstBit << std::endl;
    std::cout << "secondBit1: " << &secondBit << std::endl;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "BitField")) {
        continue;
      }
      if (firstBit < 0) {
        absl::SimpleAtoi(arg, &firstBit);
      } else {
        absl::SimpleAtoi(arg, &secondBit);
      }
    }
    if (firstBit < 0) {
      firstBit = 0;
      secondBit = 0;
    }
    if (secondBit <= 0) {
      secondBit = firstBit;
    }

    auto bf = [firstBit, secondBit](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      // uint64_t tempVal_ = 0;
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      // if (firstBit >= 64) return -1;
      // if (secondBit >= 64) return -1;
      // int byteNum = secondBit / 8 + 1;
      // auto buffer = buf + param.offset;
      // for (int i = 0; i < byteNum; i++) {
      //   tempVal_ |= ((uint64_t)buffer[i]) << (i * 8);
      // }
      tmpVal = tmpVal >> firstBit;
      tmpVal = tmpVal << (63 - secondBit + firstBit);
      tmpVal = tmpVal >> (63 - secondBit + firstBit);
      value = (int64_t)tmpVal;
      return 0;
    };
    std::cout << "bf: " << &bf << std::endl;
    std::cout << "sizeof bf: " << sizeof(bf) << std::endl;
    return bf;
  };

  DecodeFuncMap["HexToChar"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      if (buf == nullptr) return -1;
      std::string res;
      for (int i = 0; i < param.count - 1; i = i + 2) {
        unsigned short Numb1;
        unsigned short Numb2;
        if (buf[i] >= 'A') {
          Numb1 = (toupper(buf[i]) - '0' - 7) * 16;
        } else {
          Numb1 = (buf[i] - '0') * 16;
        }

        if (buf[i + 1] >= 'A') {
          Numb2 = (toupper(buf[i + 1]) - '0' - 7);
        } else {
          Numb2 = (buf[i + 1] - '0');
        }

        res.push_back(Numb1 + Numb2);
      }
      value = res;
      return 0;
    };
    return bf;
  };

  // DecodeFuncMap["UBInt8"] = [](const std::vector<std::string> &args) -> DecodeFunc {
  //   auto bf = [args](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //     if (buf == nullptr) return -1;
  //     value = (int64_t)buf[0];
  //     return 0;
  //   };
  //   return bf;
  // };

  // EncodeFuncMap[""] = [](const std::vector<std::string> &args) -> EncodeFunc {
  //   auto bf = [args](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {

  //   };
  //   return bf;
  // };

  // DecodeFuncMap["BitField"] = [](const std::vector<std::string> &args) -> DecodeFunc {
  //   auto bf = [args](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //     int start_, pos_;
  //     uint64_t tempVal_ = 0;
  //     bool multi_ = false;
  //     try {
  //       if (param.params.find('-') != std::string::npos) {
  //         std::vector<std::string> res = absl::StrSplit(param.params, "-");
  //         start_ = std::stoi(res[0]);
  //         pos_ = std::stoi(res[1]);
  //         multi_ = true;
  //       } else {
  //         pos_ = std::stoi(param.params);
  //       }
  //     } catch (const std::exception &e) {
  //       std::cerr << e.what() << '\n';
  //       return -1;
  //     }

  //     for (int i = 0; i < param.count; i++) {
  //       tempVal_ |= ((uint64_t)buf[param.count - i - 1]) << (i * 8);
  //     }

  //     if (multi_) {
  //       tempVal_ = tempVal_ >> start_;
  //       tempVal_ = tempVal_ << (param.count * 8 - pos_ - 1 + start_);
  //       tempVal_ = tempVal_ >> (param.count * 8 - pos_ - 1 + start_);
  //       value = (int64_t)tempVal_;
  //     } else {
  //       value = (int64_t)((tempVal_ >> pos_) & 0x01);
  //     }

  //     return 0;
  //   };
  //   return bf;
  // };

  //   /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 1 ->  0x01,  257 -> 0x01
  //  * @param value 输入的值为整数，只取最后一个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["UBInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // DecodeFuncMap["UBInt8"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)buf[0];
  //   return 0;
  // };
  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 0x101 -> 1,1   0x202 -> 2,2
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["UBInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 1,1 ->  0x101   2,2 ->0x202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */

  // DecodeFuncMap["UBInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int)buf[0] << 8 | (int)buf[1]);
  //   return 0;
  // };
  // /**
  //  * @brief UBInt24 24位无符号整型（大端）
  //  * @example 0x10101 -> 1,1,1   0x20202 -> 2,2,2
  //  * @param value 输入的值为整数，只取最后三个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["UBInt24"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[2] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief UBInt24 24位无符号整型（大端）
  //  * @example 1,1，1 ->  0x10101   2，2,2 ->0x20202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为三个字节大小的整数
  //  */

  // DecodeFuncMap["UBInt24"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int)buf[0] << 16 | (int)buf[1] << 8 | (int)buf[2]);
  //   return 0;
  // };
  // /**
  //  * @brief UBInt32 32位无符号整型（大端）
  //  * @example 0x1010101 -> 1,1,1，1  0x20202 -> 2,2,2，2
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["UBInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 24;
  //   buf[1] = std::get<0>(value) >> 16;
  //   buf[2] = std::get<0>(value) >> 8;
  //   buf[3] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief UBInt32 32位无符号整型（大端）
  //  * @example 1,1，1，1 ->  0x1010101   2，2,2，2 ->0x2020202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */

  // DecodeFuncMap["UBInt32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int)buf[0] << 24 | (int)buf[1] << 16 | (int)buf[2] << 8 | (int)buf[3]);
  //   return 0;
  // };
  // /**
  //  * @brief UBInt64 64位无符号整型（大端）
  //  * @example 0x101010101010101 -> 1,1,1，1，1,1,1，1  0x20202020202 ->
  //  * 2,2,2，2，2,2,2，2
  //  * @param value 输入的值为整数，只取最后八个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["UBInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 56;
  //   buf[1] = std::get<0>(value) >> 48;
  //   buf[2] = std::get<0>(value) >> 40;
  //   buf[3] = std::get<0>(value) >> 32;
  //   buf[4] = std::get<0>(value) >> 24;
  //   buf[5] = std::get<0>(value) >> 16;
  //   buf[6] = std::get<0>(value) >> 8;
  //   buf[7] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief UBInt64 64位无符号整型（大端）
  //  * @example 1,1,1，1，1,1,1，1-> 0x101010101010101
  //  * 2,2,2，2，2,2,2，2->0x20202020202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为八个字节大小的整数
  //  */

  // DecodeFuncMap["UBInt64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int64_t)buf[0] << 56 | (int64_t)buf[1] << 48 | (int64_t)buf[2] << 40 | (int64_t)buf[3] << 32 | (int)buf[4] << 24 | (int)buf[5] << 16 |
  //                     (int)buf[6] << 8 | (int)buf[7]);
  //   return 0;
  // };
  // /**
  //  * @brief ULInt8 8位无符号整型（小端）
  //  * @example  1-> 0x01
  //  * @param value 输入的值为整数，只取最后一个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["ULInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);

  //   return 0;
  // };

  // /**
  //  * @brief ULInt8 8位无符号整型（小端）
  //  * @example  0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节大小的整数
  //  */
  // DecodeFuncMap["ULInt8"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)(buf[0]);
  //   return 0;
  // };
  // /**
  //  * @brief ULInt16 16位无符号整型（小端）
  //  * @example  258 -> 0x02 01
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["ULInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief ULInt16 16位无符号整型（小端）
  //  * @example 0x02 01 -> 258
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */

  // DecodeFuncMap["ULInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int)buf[1] << 8 | (int)buf[0]);
  //   return 0;
  // };
  // //     /**
  // //  * @brief ULInt24 24位无符号整型（小端）
  // //  * @example
  // //  * @param value 输入的值为整数，只取最后两个字节
  // //  * @param params 不需要
  // //  * @param buf 生成的8位二进制数据
  // //  */
  // EncodeFuncMap["ULInt24"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为三个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["ULInt24"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int)buf[2] << 16 | (int)buf[1] << 8 | (int)buf[0]);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int24的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["ULInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[3] = std::get<0>(value) >> 24;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为四个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["ULInt32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int)buf[3] << 24 | (int)buf[2] << 16 | (int)buf[1] << 8 | (int)buf[0]);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int32的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["ULInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[7] = std::get<0>(value) >> 56;
  //   buf[6] = std::get<0>(value) >> 48;
  //   buf[5] = std::get<0>(value) >> 40;
  //   buf[4] = std::get<0>(value) >> 32;
  //   buf[3] = std::get<0>(value) >> 24;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为八个字节数值输出到buff
  //  */

  // DecodeFuncMap["ULInt64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   value = (int64_t)((int64_t)buf[7] << 56 | (int64_t)buf[6] << 48 | (int64_t)buf[5] << 40 | (int64_t)buf[4] << 32 | (int)buf[3] << 24 | (int)buf[2] << 16 |
  //                     (int)buf[1] << 8 | (int)buf[0]);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // EncodeFuncMap["SBInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参value转化为单个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["SBInt8"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int8_t res = buf[0];
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 大端，大端，根据入参buf，输出单个字节数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SBInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参value转化为两个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["SBInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int16_t res = (int16_t)buf[0] << 8 | (int16_t)buf[1];
  //   value = (int64_t)res;

  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参buf，输出int16的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SBInt24"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[2] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参value转化为三个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["SBInt24"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   res = (int64_t)((int)buf[0] << 16 | (int)buf[1] << 8 | (int)buf[2]);
  //   if ((buf[0] & 0x80) == 0x80) {
  //     value = (int64_t)((res ^ 0xFFFFFF) + 1) * -1;
  //     // std::cout << "res--------------*" << (res ^ 0xFFFFFF + 1) <<
  //     // std::endl;
  //     return 0;
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参buf，输出int24的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SBInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 24;
  //   buf[1] = std::get<0>(value) >> 16;
  //   buf[2] = std::get<0>(value) >> 8;
  //   buf[3] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参value转化为四个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["SBInt32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int32_t res = (int32_t)buf[0] << 24 | (int32_t)buf[1] << 16 | (int32_t)buf[2] << 8 | (int32_t)buf[3];
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参buf，输出int32的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SBInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 56;
  //   buf[1] = std::get<0>(value) >> 48;
  //   buf[2] = std::get<0>(value) >> 40;
  //   buf[3] = std::get<0>(value) >> 32;
  //   buf[4] = std::get<0>(value) >> 24;
  //   buf[5] = std::get<0>(value) >> 16;
  //   buf[6] = std::get<0>(value) >> 8;
  //   buf[7] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参value转化为八个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["SBInt64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = (int64_t)buf[0] << 56 | (int64_t)buf[1] << 48 | (int64_t)buf[2] << 40 | (int64_t)buf[3] << 32 | (int)buf[4] << 24 | (int)buf[5] << 16 |
  //                 (int)buf[6] << 8 | (int)buf[7];
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 大端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SLInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);

  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为单个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["SLInt8"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   uint8_t res;
  //   if ((buf[0] & 0x80) == 0x80) {
  //     res = (~buf[0] + 0x01);
  //     value = (int64_t)res * (-1);
  //   } else {
  //     value = (int64_t)buf[0];
  //   }
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出单个字节数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SLInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为两个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["SLInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   res = (int64_t)((int)buf[1] << 8 | (int)buf[0]);
  //   if ((buf[1] & 0x80) == 0x80) {
  //     value = (int64_t)(uint16_t(~res + 1)) * -1;
  //     return 0;
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int16的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SLInt24"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为三个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // DecodeFuncMap["SLInt24"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   res = (int64_t)((int)buf[2] << 16 | (int)buf[1] << 8 | (int)buf[0]);
  //   if ((buf[2] & 0x80) == 0x80) {
  //     value = (int64_t)((res ^ 0xFFFFFF) + 1) * -1;
  //     return 0;
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int24的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SLInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[3] = std::get<0>(value) >> 24;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为四个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["SLInt32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   res = (int64_t)((int)buf[3] << 24 | (int)buf[2] << 16 | (int)buf[1] << 8 | (int)buf[0]);
  //   if ((buf[3] & 0x80) == 0x80) {
  //     value = (int64_t)(uint32_t(~res + 1)) * -1;
  //     return 0;
  //   }
  //   value = (int64_t)res;
  //   // std::cout << "res--------------*" << res << std::endl;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int32的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["SLInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[7] = std::get<0>(value) >> 56;
  //   buf[6] = std::get<0>(value) >> 48;
  //   buf[5] = std::get<0>(value) >> 40;
  //   buf[4] = std::get<0>(value) >> 32;
  //   buf[3] = std::get<0>(value) >> 24;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为八个字节数值输出到buff
  //  */

  // DecodeFuncMap["SLInt64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   res = (int64_t)((int64_t)buf[7] << 56 | (int64_t)buf[6] << 48 | (int64_t)buf[5] << 40 | (int64_t)buf[4] << 32 | (int)buf[3] << 24 | (int)buf[2] << 16 |
  //                   (int)buf[1] << 8 | (int)buf[0]);
  //   if ((buf[7] & 0x80) == 0x80) {
  //     value = (int64_t)(uint64_t(~res + 1)) * -1;
  //     return 0;
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // EncodeFuncMap["BFloat32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;

  //   float fval = std::get<1>(value);
  //   int val = *(int *)&fval;

  //   buf[0] = val >> 24;
  //   buf[1] = val >> 16;
  //   buf[2] = val >> 8;
  //   buf[3] = val;
  //   return 0;
  // };

  // /**
  //  * @brief BFloat32 交换高位两字节和低位两字节解析成float型
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["BFloat32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int tempval;
  //   tempval = (((int)buf[0]) << 24 | ((int)buf[1]) << 16 | ((int)buf[2]) << 8 | ((int)buf[3]));
  //   float res = (*(float *)&tempval);
  //   // float res = (float)tempval;
  //   value = (double)res;
  //   return 0;
  // };

  // /**
  //  * @brief 小端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // EncodeFuncMap["BFloat64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;

  //   double fval = std::get<1>(value);
  //   int64_t val = *(int64_t *)&fval;

  //   buf[0] = val >> 56;
  //   buf[1] = val >> 48;
  //   buf[2] = val >> 40;
  //   buf[3] = val >> 32;
  //   buf[4] = val >> 24;
  //   buf[5] = val >> 16;
  //   buf[6] = val >> 8;
  //   buf[7] = val;
  //   return 0;
  // };
  // /**
  //  * @brief L2Float 交换高位两字节和低位两字节解析成float型
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["BFloat64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t tempval;
  //   tempval = ((int64_t)buf[0]) << 56 | ((int64_t)buf[1]) << 48 | ((int64_t)buf[2]) << 40 | ((int64_t)buf[3]) << 32 | ((int64_t)buf[4]) << 24 |
  //             ((int)buf[5]) << 16 | ((int)buf[6]) << 8 | ((int)buf[7]);
  //   double res = (*(double *)&tempval);
  //   // float res = (float)tempval;
  //   value = res;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // /**
  //  * @brief Low16H 无符号编码成两字节后交换高低字节
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["LFloat32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;

  //   float fval = std::get<1>(value);
  //   int val = *(int *)&fval;

  //   buf[0] = val;
  //   buf[1] = val >> 8;
  //   buf[2] = val >> 16;
  //   buf[3] = val >> 24;
  //   return 0;
  // };

  // /**
  //  * @brief BFloat32 交换高位两字节和低位两字节解析成float型
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["LFloat32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int tempval;
  //   tempval = (((int)buf[3]) << 24 | ((int)buf[2]) << 16 | ((int)buf[1]) << 8 | ((int)buf[0]));
  //   float res = (*(float *)&tempval);
  //   // float res = (float)tempval;
  //   value = (double)res;
  //   return 0;
  // };

  // /**
  //  * @brief 小端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // EncodeFuncMap["LFloat64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;

  //   double fval = std::get<1>(value);
  //   int64_t val = *(int64_t *)&fval;

  //   buf[7] = val >> 56;
  //   buf[6] = val >> 48;
  //   buf[5] = val >> 40;
  //   buf[4] = val >> 32;
  //   buf[3] = val >> 24;
  //   buf[2] = val >> 16;
  //   buf[1] = val >> 8;
  //   buf[0] = val;
  //   return 0;
  // };
  // /**
  //  * @brief L2Float 交换高位两字节和低位两字节解析成float型
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["LFloat64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t tempval;
  //   tempval = ((int64_t)buf[7]) << 56 | ((int64_t)buf[6]) << 48 | ((int64_t)buf[5]) << 40 | ((int64_t)buf[4]) << 32 | ((int64_t)buf[3]) << 24 |
  //             ((int)buf[2]) << 16 | ((int)buf[1]) << 8 | ((int)buf[0]);
  //   double res = (*(double *)&tempval);
  //   // float res = (float)tempval;
  //   value = res;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int64的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */

  // /**
  //  * @brief Low16H 无符号编码成两字节后交换高低字节
  //  * @param buf 生成的8位二进制数据
  //  */
  // // EncodeFuncMap["Low16H"] = [](const IntDoubleString &value, const
  // // CodecParam &param, uint8_t *buf) -> int
  // // {
  // //     // 编解码功能
  // //     if (value.index() != 0)
  // //         return -1;
  // //     buf[1] = std::get<0>(value) >> 8;
  // //     buf[0] = std::get<0>(value);
  // //     return 0;
  // // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // DecodeFuncMap["SHBInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int16_t res = 0;
  //   res = (int16_t)buf[0] << 8 | (int16_t)buf[1];
  //   if ((buf[0] & 0x80) == 0x80) {
  //     res = (res & 0x7FFF) * (-1);
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["SHLInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int16_t res = 0;
  //   res = (int16_t)buf[1] << 8 | (int16_t)buf[0];
  //   if ((buf[1] & 0x80) == 0x80) {
  //     res = (res & 0x7FFF) * (-1);
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["BB30"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   if (buf == nullptr) return -1;
  //   int64_t tmp = 0x00;
  //   int64_t sum = 0x00;
  //   int64_t mmp = 0x00;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (i % 2 == 0) {
  //       if (buf[i] >= 0x41) {
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) + 0x90);
  //       } else
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)));
  //     } else {
  //       if (buf[i] >= 0x41) {
  //         mmp = (int64_t)(((uint8_t)((int)(buf[i] << 4)) / 16) + 0x09);
  //       } else
  //         mmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) / 16);
  //     }
  //     if (i % 2 != 0) {
  //       sum = (sum << 8) | (tmp | mmp);
  //     }
  //   }
  //   value = (int64_t)sum;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["BB30"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 2) return -1;
  //   std::string res = std::get<2>(value);
  //   int prt[256];
  //   for (auto i = 0; i < 2 * param.count; i++) {
  //     prt[i] = int(res[i]);
  //     buf[i] = (uint8_t)(prt[i] | 0x30);
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["B30B"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   uint8_t ptm[256];
  //   uint64_t str = 0x00;
  //   for (auto i = 0, j = 0; i < param.count; i++, j = j + 2) {
  //     ptm[j] = ((uint8_t)(buf[i] >> 4) | 0x30);
  //     ptm[j + 1] = (((uint8_t)(buf[i] << 4) / 16) | 0x30);
  //   }
  //   for (auto i = 0; i < param.count * 2; i++) {
  //     str = (int64_t)((str << 8) | (uint8_t)ptm[i]);
  //   }
  //   value = (int64_t)str;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["HEXSTRBFloat32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   unsigned short but[10];
  //   uint16_t j = 0;
  //   for (auto i = 0; i < 8; i = i + 2) {
  //     but[j] = TwoHexCharToChar((char)buf[i], (char)buf[i + 1]);
  //     j++;
  //   }
  //   int tempval;
  //   tempval = (((int)but[0]) << 24 | ((int)but[1]) << 16 | ((int)but[2]) << 8 | ((int)but[3]));
  //   float res = (*(float *)&tempval);
  //   value = (double)res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRBFloat32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;
  //   float fval = std::get<1>(value);
  //   int val = *(int *)&fval;
  //   uint8_t mmp[8];
  //   mmp[0] = val >> 24;
  //   mmp[1] = val >> 16;
  //   mmp[2] = val >> 8;
  //   mmp[3] = val;

  //   int8_t tmp[20];
  //   tmp[0] = mmp[0] >> 4;
  //   tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
  //   tmp[2] = mmp[1] >> 4;
  //   tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
  //   tmp[4] = mmp[2] >> 4;
  //   tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
  //   tmp[6] = mmp[3] >> 4;
  //   tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;

  //   for (auto i = 0; i < 8; i++) {
  //     buf[i] = (uint8_t)HexTOChar(tmp[i]);
  //   }

  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据*/
  // DecodeFuncMap["HEXSTRLFloat32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   unsigned short but[10];
  //   uint16_t j = 0;
  //   for (auto i = 0; i < 8; i = i + 2) {
  //     but[j] = TwoHexCharToChar((char)buf[i], (char)buf[i + 1]);
  //     j++;
  //   }
  //   int tempval;
  //   tempval = (((int)but[3]) << 24 | ((int)but[2]) << 16 | ((int)but[1]) << 8 | ((int)but[0]));
  //   float res = (*(float *)&tempval);
  //   value = (double)res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRLFloat32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;
  //   float fval = std::get<1>(value);
  //   int val = *(int *)&fval;

  //   uint8_t mmp[8];
  //   mmp[3] = val >> 24;
  //   mmp[2] = val >> 16;
  //   mmp[1] = val >> 8;
  //   mmp[0] = val;

  //   int8_t tmp[20];
  //   tmp[0] = mmp[0] >> 4;
  //   tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
  //   tmp[2] = mmp[1] >> 4;
  //   tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
  //   tmp[4] = mmp[2] >> 4;
  //   tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
  //   tmp[6] = mmp[3] >> 4;
  //   tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;

  //   for (auto i = 0; i < 8; i++) {
  //     buf[i] = (uint8_t)HexTOChar(tmp[i]);
  //   }
  //   return 0;
  // };
  // DecodeFuncMap["HEXSTRBFloat64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   unsigned short but[8];
  //   uint16_t j = 0;
  //   for (auto i = 0; i < 16; i = i + 2) {
  //     but[j] = TwoHexCharToChar((char)buf[i], (char)buf[i + 1]);
  //     j++;
  //   }
  //   int64_t tempval;
  //   tempval = ((int64_t)but[0]) << 56 | ((int64_t)but[1]) << 48 | ((int64_t)but[2]) << 40 | ((int64_t)but[3]) << 32 | ((int64_t)but[4]) << 24 |
  //             ((int)but[5]) << 16 | ((int)but[6]) << 8 | ((int)but[7]);
  //   double res = (*(double *)&tempval);
  //   value = (double)res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRBFloat64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;
  //   double fval = std::get<1>(value);
  //   int64_t val = *(int64_t *)&fval;

  //   uint8_t mmp[8];
  //   mmp[0] = val >> 56;
  //   mmp[1] = val >> 48;
  //   mmp[2] = val >> 40;
  //   mmp[3] = val >> 32;
  //   mmp[4] = val >> 24;
  //   mmp[5] = val >> 16;
  //   mmp[6] = val >> 8;
  //   mmp[7] = val;

  //   int8_t tmp[20];
  //   tmp[0] = mmp[0] >> 4;
  //   tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
  //   tmp[2] = mmp[1] >> 4;
  //   tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
  //   tmp[4] = mmp[2] >> 4;
  //   tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
  //   tmp[6] = mmp[3] >> 4;
  //   tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;
  //   tmp[8] = mmp[4] >> 4;
  //   tmp[9] = ((uint8_t)(mmp[4] << 4)) / 16;
  //   tmp[10] = mmp[5] >> 4;
  //   tmp[11] = ((uint8_t)(mmp[5] << 4)) / 16;
  //   tmp[12] = mmp[6] >> 4;
  //   tmp[13] = ((uint8_t)(mmp[6] << 4)) / 16;
  //   tmp[14] = mmp[7] >> 4;
  //   tmp[15] = ((uint8_t)(mmp[7] << 4)) / 16;

  //   for (auto i = 0; i < 16; i++) {
  //     buf[i] = (uint8_t)HexTOChar(tmp[i]);
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据*/
  // DecodeFuncMap["HEXSTRLFloat64"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   unsigned short but[8];
  //   uint16_t j = 0;
  //   for (auto i = 0; i < 16; i = i + 2) {
  //     but[j] = TwoHexCharToChar((char)buf[i], (char)buf[i + 1]);
  //     j++;
  //   }
  //   int64_t tempval;
  //   tempval = ((int64_t)but[7]) << 56 | ((int64_t)but[6]) << 48 | ((int64_t)but[5]) << 40 | ((int64_t)but[4]) << 32 | ((int64_t)but[3]) << 24 |
  //             ((int)but[2]) << 16 | ((int)but[1]) << 8 | ((int)but[0]);
  //   double res = (*(double *)&tempval);
  //   value = (double)res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRLFloat64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 1) return -1;
  //   double fval = std::get<1>(value);
  //   int64_t val = *(int64_t *)&fval;

  //   uint8_t mmp[8];
  //   mmp[7] = val >> 56;
  //   mmp[6] = val >> 48;
  //   mmp[5] = val >> 40;
  //   mmp[4] = val >> 32;
  //   mmp[3] = val >> 24;
  //   mmp[2] = val >> 16;
  //   mmp[1] = val >> 8;
  //   mmp[0] = val;

  //   int8_t tmp[20];
  //   tmp[0] = mmp[0] >> 4;
  //   tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
  //   tmp[2] = mmp[1] >> 4;
  //   tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
  //   tmp[4] = mmp[2] >> 4;
  //   tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
  //   tmp[6] = mmp[3] >> 4;
  //   tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;
  //   tmp[8] = mmp[4] >> 4;
  //   tmp[9] = ((uint8_t)(mmp[4] << 4)) / 16;
  //   tmp[10] = mmp[5] >> 4;
  //   tmp[11] = ((uint8_t)(mmp[5] << 4)) / 16;
  //   tmp[12] = mmp[6] >> 4;
  //   tmp[13] = ((uint8_t)(mmp[6] << 4)) / 16;
  //   tmp[14] = mmp[7] >> 4;
  //   tmp[15] = ((uint8_t)(mmp[7] << 4)) / 16;

  //   for (auto i = 0; i < 16; i++) {
  //     buf[i] = (uint8_t)HexTOChar(tmp[i]);
  //   }
  //   return 0;
  // };
  // DecodeFuncMap["HB"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   uint8_t prt[256];
  //   uint8_t mmp[256];
  //   uint8_t str[256];
  //   uint8_t tmp[256];

  //   for (auto i = 0; i < (param.count + param.offset); i++) {
  //     mmp[i] = buf[i] >> 4;
  //   }
  //   for (auto i = 0; i < (param.count + param.offset); i++) {
  //     prt[i] = ((uint8_t)(buf[i] << 4)) / 16;
  //   }
  //   for (auto i = (int)param.offset, j = 0; i < (param.count + param.offset); i++, j++) {
  //     str[j] = (uint8_t)HexTOChar(mmp[i]);
  //     tmp[j] = (uint8_t)HexTOChar(prt[i]);
  //   }
  //   char fss[1024];
  //   for (auto i = 0, j = 0; i < param.count; i++, j = j + 2) {
  //     fss[j] = (char)str[i];
  //     fss[j + 1] = (char)tmp[i];
  //   }
  //   fss[2 * param.count] = '\0';
  //   value = (std::string)(fss);
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HB"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 2) return -1;
  //   std::string res = std::get<2>(value);
  //   int prt[256];
  //   for (auto i = 0; i < 2 * param.count; i++) {
  //     prt[i] = int(res[i]);
  //   }
  //   for (auto i = 0, j = 0; i < param.count; i++, j = j + 2) {
  //     buf[i] = (uint8_t)(prt[j] << 4) | ((uint8_t)(prt[j + 1] << 4)) / 16;
  //   }
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为四个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["BH"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int64_t tmp = 0x00;
  //   int64_t sum = 0x00;
  //   int64_t mmp = 0x00;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (i % 2 == 0) {
  //       if (buf[i] >= 0x41) {
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) + 0x90);
  //       } else
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)));
  //     } else {
  //       if (buf[i] >= 0x41) {
  //         mmp = (int64_t)(((uint8_t)((int)(buf[i] << 4)) / 16) + 0x09);
  //       } else
  //         mmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) / 16);
  //     }
  //     if (i % 2 != 0) {
  //       sum = (sum << 8) | (tmp | mmp);
  //     }
  //   }
  //   value = (int64_t)sum;
  //   return 0;
  // };
  // EncodeFuncMap["BH"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   uint8_t data[256];
  //   uint8_t prt[256];
  //   uint8_t mmp[256];
  //   uint8_t str[256];
  //   uint8_t tmp[256];
  //   int num = 0;
  //   for (auto i = 0; i < param.count; i++) {
  //     data[i] = std::get<0>(value) >> (8 * i);
  //   }
  //   for (auto i = 0; i < (param.count); i++) {
  //     mmp[i] = data[i] >> 4;
  //   }
  //   for (auto i = 0; i < (param.count); i++) {
  //     prt[i] = ((uint8_t)(data[i] << 4)) / 16;
  //   }
  //   for (auto i = 0, j = 0; i < (param.count); i++) {
  //     str[i] = (uint8_t)HexTOChar(mmp[i]);
  //     tmp[i] = (uint8_t)HexTOChar(prt[i]);
  //   }
  //   for (auto i = 0, j = 0; i < (2 * param.count); i++, j = j + 2) {
  //     buf[j] = (uint8_t)str[i];
  //     buf[(2 * param.count - 1 - j)] = (uint8_t)tmp[i];
  //   }
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参value转化为四个字节数值输出到buff
  //  *        函数原型为：int(*)(const IntDoubleString &value, const CodecParam
  //  * &param, uint8_t *buf);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["AsciiString"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   uint8_t ptm[256];
  //   char str[256];
  //   for (auto i = 0; i < param.count; i++) {
  //     if (buf[i] >= 0x41) {
  //       ptm[i] = (uint8_t)(((uint8_t)(buf[i] << 4)) / 16) + 0x09;
  //     } else
  //       ptm[i] = (uint8_t)(((uint8_t)(buf[i] << 4)) / 16);
  //   }
  //   for (auto i = 0; i < param.count; i++) {
  //     str[i] = HexTOChar(ptm[i]);
  //   }
  //   str[param.count] = '\0';
  //   value = (std::string)str;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["B30UBInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int64_t tmp = 0x00;
  //   int64_t sum = 0x00;
  //   int64_t mmp = 0x00;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (i % 2 == 0) {
  //       if (buf[i] >= 0x41) {
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) + 0x90);
  //       } else
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)));
  //     } else {
  //       if (buf[i] >= 0x41) {
  //         mmp = (int64_t)(((uint8_t)((int)(buf[i] << 4)) / 16) + 0x09);
  //       } else
  //         mmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) / 16);
  //     }
  //     if (i % 2 != 0) {
  //       sum = (sum << 8) | (tmp | mmp);
  //     }
  //   }
  //   value = (int64_t)sum;
  //   return 0;
  // };
  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["B30ULInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int64_t tmp = 0x00;
  //   int64_t sum = 0x00;
  //   int64_t mmp = 0x00;
  //   uint8_t k = 0;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (i % 2 == 0) {
  //       if (buf[i] >= 0x41) {
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) + 0x90);
  //       } else
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)));
  //     } else {
  //       if (buf[i] >= 0x41) {
  //         mmp = (int64_t)(((uint8_t)((int)(buf[i] << 4)) / 16) + 0x09);
  //       } else
  //         mmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) / 16);
  //     }
  //     if (i % 2 != 0) {
  //       sum = sum | ((tmp | mmp) << (8 * k));
  //       k++;
  //     }
  //   }
  //   value = (int64_t)sum;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["B30SBInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int64_t tmp = 0x00;
  //   int32_t sum = 0x00;
  //   int64_t mmp = 0x00;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (i % 2 == 0) {
  //       if (buf[i] >= 0x41) {
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) + 0x90);
  //       } else
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)));
  //     } else {
  //       if (buf[i] >= 0x41) {
  //         mmp = (int64_t)(((uint8_t)((int)(buf[i] << 4)) / 16) + 0x09);
  //       } else
  //         mmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) / 16);
  //     }
  //     if (i % 2 != 0) {
  //       sum = (int32_t)(sum << 8) | (tmp | mmp);
  //     }
  //   }
  //   value = (int64_t)sum;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["B30SLInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int64_t tmp = 0x00;
  //   int32_t sum = 0x00;
  //   int64_t mmp = 0x00;
  //   uint8_t k = 0;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (i % 2 == 0) {
  //       if (buf[i] >= 0x41) {
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) + 0x90);
  //       } else
  //         tmp = (int64_t)((uint8_t)((int)(buf[i] << 4)));
  //     } else {
  //       if (buf[i] >= 0x41) {
  //         mmp = (int64_t)(((uint8_t)((int)(buf[i] << 4)) / 16) + 0x09);
  //       } else
  //         mmp = (int64_t)((uint8_t)((int)(buf[i] << 4)) / 16);
  //     }
  //     if (i % 2 != 0) {
  //       sum = (int32_t)(sum | ((tmp | mmp) << (8 * k)));
  //       k++;
  //     }
  //   }
  //   value = (int64_t)sum;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["B30UBInt8"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   int64_t sum = 0x00;
  //   int64_t ptm = 0x00;
  //   int64_t mmp = 0x00;
  //   if (buf[0] >= 0x41) {
  //     sum = (int64_t)((uint8_t)(buf[0] << 4) + 0x90);
  //   } else
  //     sum = (int64_t)((uint8_t)(buf[0] << 4));
  //   if (buf[1] >= 0x41) {
  //     ptm = (int64_t)((((uint8_t)(buf[1] << 4)) / 16) + 0x09);
  //   } else
  //     ptm = (int64_t)(((uint8_t)(buf[1] << 4)) / 16);
  //   mmp = (sum | ptm);
  //   value = (int64_t)mmp;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // DecodeFuncMap["HexString"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   uint8_t prt[256];
  //   uint8_t mmp[256];
  //   uint8_t str[256];
  //   uint8_t tmp[256];
  //   int num = 0;

  //   for (auto i = 0; i < (param.count); i++) {
  //     mmp[i] = buf[i] >> 4;
  //   }
  //   for (auto i = 0; i < (param.count); i++) {
  //     prt[i] = ((uint8_t)(buf[i] << 4)) / 16;
  //   }
  //   for (auto i = 0, j = 0; i < (param.count); i++) {
  //     str[i] = (uint8_t)HexTOChar(mmp[i]);
  //     tmp[i] = (uint8_t)HexTOChar(prt[i]);
  //   }
  //   char fss[1024];
  //   for (auto i = 0, j = 0; i < (2 * param.count); i++, j = j + 2) {
  //     fss[j] = (char)str[i];
  //     fss[j + 1] = (char)tmp[i];
  //   }
  //   for (auto i = 0; i >= 0; i++) {
  //     if (((int)buf[i]) == 0) {
  //       break;
  //     }
  //     num++;
  //   }
  //   if (param.offset <= num) {
  //     fss[param.count * 2] = '\0';
  //   } else {
  //     for (auto i = 0; i <= param.offset - num; i++) {
  //       fss[param.count * 2 + i] = '0';
  //     }
  //     fss[param.count * 2 + (param.offset - num)] = '\0';
  //   }
  //   value = (std::string)(fss);
  //   return 0;
  // };
  // DecodeFuncMap["HEXB30"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   std::string res;
  //   for (auto i = 0; i < param.count; i++) {
  //     if (buf[i] < 0x3A) {
  //       res.push_back((char)buf[i]);
  //     } else
  //       res.push_back((char)(buf[i] + 0x07));
  //   }
  //   value = res;
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["SHBInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   if (std::get<0>(value) >= 0) {
  //     buf[0] = (std::get<0>(value));
  //   } else
  //     buf[0] = ~((std::get<0>(value)) - 1) | 0x80;

  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHBInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   if ((std::get<0>(value) >> 8) == 0) {
  //     buf[0] = buf[0];
  //   } else {
  //     buf[1] = ~(buf[1] - 1);
  //     buf[0] = (~buf[0]) | 0x80;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHBInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 24;
  //   buf[1] = std::get<0>(value) >> 16;
  //   buf[2] = std::get<0>(value) >> 8;
  //   buf[3] = std::get<0>(value);
  //   if ((std::get<0>(value) >> 24) == 0) {
  //     buf[0] = buf[0];
  //   } else {
  //     buf[3] = ~(buf[3] - 1);
  //     buf[2] = ~buf[2];
  //     buf[1] = ~buf[1];
  //     buf[0] = (~buf[0]) | 0x80;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHBInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 56;
  //   buf[1] = std::get<0>(value) >> 48;
  //   buf[2] = std::get<0>(value) >> 40;
  //   buf[3] = std::get<0>(value) >> 32;
  //   buf[4] = std::get<0>(value) >> 24;
  //   buf[5] = std::get<0>(value) >> 16;
  //   buf[6] = std::get<0>(value) >> 8;
  //   buf[7] = std::get<0>(value);
  //   if ((std::get<0>(value) >> 56) == 0) {
  //     buf[0] = buf[0];
  //   } else {
  //     buf[7] = ~(buf[7] - 1);
  //     buf[6] = ~buf[6];
  //     buf[5] = ~buf[5];
  //     buf[4] = ~buf[4];
  //     buf[3] = ~buf[3];
  //     buf[2] = ~buf[2];
  //     buf[1] = ~buf[1];
  //     buf[0] = (~buf[0]) | 0x80;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHLInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   if (std::get<0>(value) >= 0) {
  //     buf[0] = (std::get<0>(value));
  //   } else
  //     buf[0] = ~((std::get<0>(value)) - 1) | 0x80;

  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHLInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   if ((std::get<0>(value) >> 8) == 0) {
  //     buf[0] = buf[0];
  //   } else {
  //     buf[0] = ~(buf[0] - 1);
  //     buf[1] = (~buf[1]) | 0x80;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHLInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[3] = std::get<0>(value) >> 24;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   if ((std::get<0>(value) >> 24) == 0) {
  //     buf[0] = buf[0];
  //   } else {
  //     buf[0] = ~(buf[0] - 1);
  //     buf[1] = ~buf[1];
  //     buf[2] = ~buf[2];
  //     buf[3] = (~buf[3]) | 0x80;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["SHLInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[7] = std::get<0>(value) >> 56;
  //   buf[6] = std::get<0>(value) >> 48;
  //   buf[5] = std::get<0>(value) >> 40;
  //   buf[4] = std::get<0>(value) >> 32;
  //   buf[3] = std::get<0>(value) >> 24;
  //   buf[2] = std::get<0>(value) >> 16;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   if ((std::get<0>(value) >> 56) == 0) {
  //     buf[0] = buf[0];
  //   } else {
  //     buf[0] = ~(buf[0] - 1);
  //     buf[1] = ~buf[1];
  //     buf[2] = ~buf[2];
  //     buf[3] = ~buf[3];
  //     buf[4] = ~buf[4];
  //     buf[5] = ~buf[5];
  //     buf[6] = ~buf[6];
  //     buf[7] = (~buf[7]) | 0x80;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // EncodeFuncMap["HUBInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[1] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */

  // EncodeFuncMap["HUBInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = ((uint8_t)((std::get<0>(value) >> 8) >> 4)) | 0x30;
  //   buf[1] = (((uint8_t)((std::get<0>(value) >> 8) << 4)) / 16) | 0x30;
  //   buf[2] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[3] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // EncodeFuncMap["HUBInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = ((uint8_t)((std::get<0>(value) >> 24) >> 4)) | 0x30;
  //   buf[1] = (((uint8_t)((std::get<0>(value) >> 24) << 4)) / 16) | 0x30;
  //   buf[2] = ((uint8_t)((std::get<0>(value) >> 16) >> 4)) | 0x30;
  //   buf[3] = (((uint8_t)((std::get<0>(value) >> 16) << 4)) / 16) | 0x30;
  //   buf[4] = ((uint8_t)((std::get<0>(value) >> 8) >> 4)) | 0x30;
  //   buf[5] = (((uint8_t)((std::get<0>(value) >> 8) << 4)) / 16) | 0x30;
  //   buf[6] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[7] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // EncodeFuncMap["HUBInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = ((uint8_t)((std::get<0>(value) >> 56) >> 4)) | 0x30;
  //   buf[1] = (((uint8_t)((std::get<0>(value) >> 56) << 4)) / 16) | 0x30;
  //   buf[2] = ((uint8_t)((std::get<0>(value) >> 48) >> 4)) | 0x30;
  //   buf[3] = (((uint8_t)((std::get<0>(value) >> 48) << 4)) / 16) | 0x30;
  //   buf[4] = ((uint8_t)((std::get<0>(value) >> 40) >> 4)) | 0x30;
  //   buf[5] = (((uint8_t)((std::get<0>(value) >> 40) << 4)) / 16) | 0x30;
  //   buf[6] = ((uint8_t)((std::get<0>(value) >> 32) >> 4)) | 0x30;
  //   buf[7] = (((uint8_t)((std::get<0>(value) >> 32) << 4)) / 16) | 0x30;
  //   buf[8] = ((uint8_t)((std::get<0>(value) >> 24) >> 4)) | 0x30;
  //   buf[9] = (((uint8_t)((std::get<0>(value) >> 24) << 4)) / 16) | 0x30;
  //   buf[10] = ((uint8_t)((std::get<0>(value) >> 16) >> 4)) | 0x30;
  //   buf[11] = (((uint8_t)((std::get<0>(value) >> 16) << 4)) / 16) | 0x30;
  //   buf[12] = ((uint8_t)((std::get<0>(value) >> 8) >> 4)) | 0x30;
  //   buf[13] = (((uint8_t)((std::get<0>(value) >> 8) << 4)) / 16) | 0x30;
  //   buf[14] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[15] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // EncodeFuncMap["HULInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[0] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */

  // EncodeFuncMap["HULInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[3] = ((uint8_t)((std::get<0>(value) >> 8) >> 4)) | 0x30;
  //   buf[2] = (((uint8_t)((std::get<0>(value) >> 8) << 4)) / 16) | 0x30;
  //   buf[1] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[0] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // EncodeFuncMap["HULInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[7] = ((uint8_t)((std::get<0>(value) >> 24) >> 4)) | 0x30;
  //   buf[6] = (((uint8_t)((std::get<0>(value) >> 24) << 4)) / 16) | 0x30;
  //   buf[5] = ((uint8_t)((std::get<0>(value) >> 16) >> 4)) | 0x30;
  //   buf[4] = (((uint8_t)((std::get<0>(value) >> 16) << 4)) / 16) | 0x30;
  //   buf[3] = ((uint8_t)((std::get<0>(value) >> 8) >> 4)) | 0x30;
  //   buf[2] = (((uint8_t)((std::get<0>(value) >> 8) << 4)) / 16) | 0x30;
  //   buf[1] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[0] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // EncodeFuncMap["HULInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[15] = ((uint8_t)((std::get<0>(value) >> 56) >> 4)) | 0x30;
  //   buf[14] = (((uint8_t)((std::get<0>(value) >> 56) << 4)) / 16) | 0x30;
  //   buf[13] = ((uint8_t)((std::get<0>(value) >> 48) >> 4)) | 0x30;
  //   buf[12] = (((uint8_t)((std::get<0>(value) >> 48) << 4)) / 16) | 0x30;
  //   buf[11] = ((uint8_t)((std::get<0>(value) >> 40) >> 4)) | 0x30;
  //   buf[10] = (((uint8_t)((std::get<0>(value) >> 40) << 4)) / 16) | 0x30;
  //   buf[9] = ((uint8_t)((std::get<0>(value) >> 32) >> 4)) | 0x30;
  //   buf[8] = (((uint8_t)((std::get<0>(value) >> 32) << 4)) / 16) | 0x30;
  //   buf[7] = ((uint8_t)((std::get<0>(value) >> 24) >> 4)) | 0x30;
  //   buf[6] = (((uint8_t)((std::get<0>(value) >> 24) << 4)) / 16) | 0x30;
  //   buf[5] = ((uint8_t)((std::get<0>(value) >> 16) >> 4)) | 0x30;
  //   buf[4] = (((uint8_t)((std::get<0>(value) >> 16) << 4)) / 16) | 0x30;
  //   buf[3] = ((uint8_t)((std::get<0>(value) >> 8) >> 4)) | 0x30;
  //   buf[2] = (((uint8_t)((std::get<0>(value) >> 8) << 4)) / 16) | 0x30;
  //   buf[1] = ((uint8_t)(std::get<0>(value) >> 4)) | 0x30;
  //   buf[0] = (((uint8_t)(std::get<0>(value) << 4)) / 16) | 0x30;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt8 8位无符号整型（大端）
  //  * @example 0x01 -> 1
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为一个字节的整数
  //  */
  // EncodeFuncMap["Low16H"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief Low16H 无符号交换高低字节
  //  * @example 0x01 02 -> 0x01 02 = 513
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // DecodeFuncMap["Low16H"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   value = (int64_t)((int)buf[1] << 8 | (int)buf[0]);
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  50594050 = 0x03 04 01 02 -> 0x01 02 03 04
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["L2"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[2] = std::get<0>(value) >> 24;
  //   buf[3] = std::get<0>(value) >> 16;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief L2 无符号交换高位两字节和低位两字节
  //  * @example 0x01 02 03 04 -> 0x03 04 01 02 = 50594050
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["L2"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   value = (int64_t)((int)buf[2] << 24 | (int)buf[3] << 16 | (int)buf[0] << 8 | (int)buf[1]);
  //   // res = data[2] << 24 | data[3] << 16 | data[0] << 8 | data[1];
  //   return 0;
  // };

  // /**
  //  * @brief L2SInt16 有符号编码成两字节后交换高低字节
  //  * @example  -32511 = 0x81 01 -> 0x01 81
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["L2SInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief L2SInt16 有符号交换高位两字节和低位两字节
  //  * @example 0x01 81 -> 0x81 01 = -32511
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // DecodeFuncMap["L2SInt16"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   int64_t res = 0;
  //   res = (int64_t)((int)buf[0] | (int)buf[1] << 8);
  //   if ((res & 0x8000) == 0x8000) {
  //     value = (~res + 1 & 0x7FFF) * -1;
  //     return 0;
  //   }
  //   value = res;
  //   return 0;
  // };

  // /**
  //  * @brief L2SInt32 有符号编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  -16 = 0xFF FF FF F0 -> 0xFF F0 FF FF
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["L2SInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[2] = std::get<0>(value) >> 24;
  //   buf[3] = std::get<0>(value) >> 16;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief L2SInt32 有符号交换高位两字节和低位两字节
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["L2SInt32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   int64_t res = 0;
  //   res = (int64_t)((int)buf[2] << 24 | (int)buf[3] << 16 | (int)buf[0] << 8 | (int)buf[1]);
  //   if ((res & 0x80000000) == 0x80000000) {
  //     value = (~res + 1 & 0x7FFFFFFF) * -1;
  //     return 0;
  //   }
  //   value = res;
  //   return 0;
  // };

  // /**
  //  * @brief L2Float float型编码成四字节后高位两字节和低位两字节交换位置
  //  * @example  -16 = 0xFF FF FF F0 -> 0xFF F0 FF FF
  //  * @param value 输入的值为整数，只取最后四个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["L2Float"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[2] = std::get<0>(value) >> 24;
  //   buf[3] = std::get<0>(value) >> 16;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };

  // /**
  //  * @brief L2Float 交换高位两字节和低位两字节解析成float型
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["L2Float"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   int tempval;
  //   tempval = (((int)buf[2]) << 24 | ((int)buf[3]) << 16 | ((int)buf[0]) << 8 | ((int)buf[1]));
  //   float res = (*(float *)&tempval);
  //   value = (double)res;
  //   return 0;
  // };
  // /**
  //  * @brief 小端，根据入参buf，输出int24的数据到value
  //  *        函数原型为：int(*)(const uint8_t *buf, const CodecParam &param,
  //  * IntDoubleString &value);
  //  * @param value 输入的浮点、整型、字符串的原始值
  //  * @param params 生成二进制时所需的参数，每个编码函数独立解析
  //  * @param buf 生成的二进制数据，内存由外部分配，并保证内存的大小足够
  //  * @return int 成功返回 XX TODO 失败返回XX TODO
  //  */
  // DecodeFuncMap["Bit"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   switch (param.count) {
  //     case 1:
  //       res = (int)buf[0];
  //       break;
  //     case 2:
  //       res = ((int)buf[0] << 8 | (int)buf[1]);
  //       break;
  //     case 4:
  //       res = ((int)buf[0] << 24 | (int)buf[1] << 16 | (int)buf[2] << 8 | (int)buf[3]);
  //       ;
  //       break;
  //     case 8:
  //       res = ((int64_t)buf[0] << 56 | (int64_t)buf[1] << 48 | (int64_t)buf[2] << 40 | (int64_t)buf[3] << 32 | (int)buf[4] << 24 | (int)buf[5] << 16 |
  //              (int)buf[6] << 8 | (int)buf[7]);
  //       break;
  //     default:
  //       break;
  //   }
  //   value = (int64_t)((res >> (param.bitoffset)) & 0x01);
  //   return 0;
  // };
  // /**
  //  * @brief L2Float 交换高位两字节和低位两字节解析成float型
  //  * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为四个字节大小的整数
  //  */
  // DecodeFuncMap["XTDFloat32"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (buf == nullptr) return -1;
  //   float targetValue = 0;
  //   int8_t signValue = (buf[0] & 0x80) ? -1 : 1;  //符号位
  //   int8_t signExp = (buf[0] & 0x40) ? -1 : 1;    //阶码符号位
  //   int exp = buf[0] & 0x3F;                      //阶码
  //   float temp1_val = pow(2, signExp * exp) * signValue;
  //   float temp2_val = 0;  //尾数
  //   int power = 1;
  //   for (int i = 1; i < 4; i++) {
  //     for (int j = 1; j < 9; j++) {
  //       int bit_val;  //位值
  //       switch (j) {
  //         case 1:
  //           bit_val = (buf[i] & 0x80) == 0x80 ? 1 : 0;
  //           break;
  //         case 2:
  //           bit_val = (buf[i] & 0x40) == 0x40 ? 1 : 0;
  //           break;
  //         case 3:
  //           bit_val = (buf[i] & 0x20) == 0x20 ? 1 : 0;
  //           break;
  //         case 4:
  //           bit_val = (buf[i] & 0x10) == 0x10 ? 1 : 0;
  //           break;
  //         case 5:
  //           bit_val = (buf[i] & 0x08) == 0x08 ? 1 : 0;
  //           break;
  //         case 6:
  //           bit_val = (buf[i] & 0x04) == 0x04 ? 1 : 0;
  //           break;
  //         case 7:
  //           bit_val = (buf[i] & 0x02) == 0x02 ? 1 : 0;
  //           break;
  //         case 8:
  //           bit_val = (buf[i] & 0x01) == 0x01 ? 1 : 0;
  //           break;
  //         default:
  //           bit_val = 0;
  //           break;
  //       }
  //       temp2_val = temp2_val + bit_val * pow(0.5, power);
  //       power++;
  //     }
  //   }
  //   targetValue = (float)(temp1_val * temp2_val);
  //   value = (double)targetValue;
  //   return 0;
  // };
  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 0x101 -> 1,1   0x202 -> 2,2
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRUBInt"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   switch (param.count) {
  //     case 1:
  //       // std::cout << "test---------------1" << std::endl;
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 2:
  //       // std::cout << "test---------------2" << std::endl;
  //       buf[0] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[2] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 4:
  //       buf[0] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[6] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     case 8:
  //       buf[0] = Asciival(((std::get<0>(value) >> 56) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value) >> 56) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 48) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 48) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 40) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 40) & 0x0F);
  //       buf[6] = Asciival(((std::get<0>(value) >> 32) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value) >> 32) & 0x0F);
  //       buf[8] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[9] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[10] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[11] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[12] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[13] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[14] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[15] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     default:
  //       break;
  //   }

  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 1,1 ->  0x101   2,2 ->0x202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */

  // DecodeFuncMap["HEXSTRUBInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   uint8_t buf_temp[8];
  //   switch (param.count) {
  //     case 2:
  //       for (auto i = 0; i < 1; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = buf_temp[0];
  //       break;
  //     case 4:
  //       for (auto i = 0; i < 2; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = (int64_t)((int)buf_temp[0] << 8 | (int)buf_temp[1]);
  //       break;
  //     case 8:
  //       for (auto i = 0; i < 4; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = (int64_t)((int64_t)buf_temp[0] << 24 | (int)buf_temp[1] << 16 | (int)buf_temp[2] << 8 | (int)buf_temp[3]);
  //       break;
  //     case 16:
  //       for (auto i = 0; i < 8; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = (int64_t)((int64_t)buf_temp[0] << 56 | (int64_t)buf_temp[1] << 48 | (int64_t)buf_temp[2] << 40 | (int64_t)buf_temp[3] << 32 |
  //                       (int64_t)buf_temp[4] << 24 | (int)buf_temp[5] << 16 | (int)buf_temp[6] << 8 | (int)buf_temp[7]);
  //       break;

  //     default:
  //       break;
  //   }
  //   value = res;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 0x101 -> 1,1   0x202 -> 2,2
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRULInt"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   switch (param.count) {
  //     case 1:
  //       // std::cout << "test---------------1" << std::endl;
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 2:
  //       // std::cout << "test---------------2" << std::endl;
  //       buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 4:
  //       buf[6] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     case 8:
  //       buf[14] = Asciival(((std::get<0>(value) >> 56) >> 4) & 0x0F);
  //       buf[15] = Asciival((std::get<0>(value) >> 56) & 0x0F);
  //       buf[12] = Asciival(((std::get<0>(value) >> 48) >> 4) & 0x0F);
  //       buf[13] = Asciival((std::get<0>(value) >> 48) & 0x0F);
  //       buf[10] = Asciival(((std::get<0>(value) >> 40) >> 4) & 0x0F);
  //       buf[11] = Asciival((std::get<0>(value) >> 40) & 0x0F);
  //       buf[8] = Asciival(((std::get<0>(value) >> 32) >> 4) & 0x0F);
  //       buf[9] = Asciival((std::get<0>(value) >> 32) & 0x0F);
  //       buf[6] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     default:
  //       break;
  //   }

  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 1,1 ->  0x101   2,2 ->0x202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */

  // DecodeFuncMap["HEXSTRULInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   uint8_t buf_temp[8];
  //   switch (param.count) {
  //     case 2:
  //       for (auto i = 0; i < 1; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = buf_temp[0];
  //       break;
  //     case 4:
  //       for (auto i = 0; i < 2; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = (int64_t)((int)buf_temp[1] << 8 | (int)buf_temp[0]);
  //       break;
  //     case 8:
  //       for (auto i = 0; i < 4; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = (int64_t)((int64_t)buf_temp[3] << 24 | (int)buf_temp[2] << 16 | (int)buf_temp[1] << 8 | (int)buf_temp[0]);
  //       break;
  //     case 16:
  //       for (auto i = 0; i < 8; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = (int64_t)((int64_t)buf_temp[7] << 56 | (int64_t)buf_temp[6] << 48 | (int64_t)buf_temp[5] << 40 | (int64_t)buf_temp[4] << 32 |
  //                       (int64_t)buf_temp[3] << 24 | (int)buf_temp[2] << 16 | (int)buf_temp[1] << 8 | (int)buf_temp[0]);
  //       break;

  //     default:
  //       break;
  //   }
  //   value = res;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 0x101 -> 1,1   0x202 -> 2,2
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRSBInt"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   switch (param.count) {
  //     case 1:
  //       // std::cout << "test---------------1" << std::endl;
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 2:
  //       // std::cout << "test---------------2" << std::endl;
  //       buf[0] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[2] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 4:
  //       buf[0] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[6] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     case 8:
  //       buf[0] = Asciival(((std::get<0>(value) >> 56) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value) >> 56) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 48) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 48) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 40) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 40) & 0x0F);
  //       buf[6] = Asciival(((std::get<0>(value) >> 32) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value) >> 32) & 0x0F);
  //       buf[8] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[9] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[10] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[11] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[12] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[13] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[14] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[15] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     default:
  //       break;
  //   }

  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 1,1 ->  0x101   2,2 ->0x202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */

  // DecodeFuncMap["HEXSTRSBInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   uint8_t buf_temp[8];
  //   switch (param.count) {
  //     case 2:
  //       for (auto i = 0; i < 1; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = buf_temp[0];
  //       break;
  //     case 4:
  //       for (auto i = 0; i < 2; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = ((int16_t)buf_temp[0] << 8 | (int16_t)buf_temp[1]);
  //       break;
  //     case 8:
  //       for (auto i = 0; i < 4; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = ((int32_t)buf_temp[0] << 24 | (int32_t)buf_temp[1] << 16 | (int32_t)buf_temp[2] << 8 | (int32_t)buf_temp[3]);
  //       break;
  //     case 16:
  //       for (auto i = 0; i < 8; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = ((int64_t)buf_temp[0] << 56 | (int64_t)buf_temp[1] << 48 | (int64_t)buf_temp[2] << 40 | (int64_t)buf_temp[3] << 32 | (int64_t)buf_temp[4] << 24
  //       |
  //              (int)buf_temp[5] << 16 | (int)buf_temp[6] << 8 | (int)buf_temp[7]);
  //       break;

  //     default:
  //       break;
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 0x101 -> 1,1   0x202 -> 2,2
  //  * @param value 输入的值为整数，只取最后两个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["HEXSTRSLInt"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   switch (param.count) {
  //     case 1:
  //       // std::cout << "test---------------1" << std::endl;
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 2:
  //       // std::cout << "test---------------2" << std::endl;
  //       buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 4:
  //       buf[6] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;
  //     case 8:
  //       buf[14] = Asciival(((std::get<0>(value) >> 56) >> 4) & 0x0F);
  //       buf[15] = Asciival((std::get<0>(value) >> 56) & 0x0F);
  //       buf[12] = Asciival(((std::get<0>(value) >> 48) >> 4) & 0x0F);
  //       buf[13] = Asciival((std::get<0>(value) >> 48) & 0x0F);
  //       buf[10] = Asciival(((std::get<0>(value) >> 40) >> 4) & 0x0F);
  //       buf[11] = Asciival((std::get<0>(value) >> 40) & 0x0F);
  //       buf[8] = Asciival(((std::get<0>(value) >> 32) >> 4) & 0x0F);
  //       buf[9] = Asciival((std::get<0>(value) >> 32) & 0x0F);
  //       buf[6] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //       buf[7] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //       buf[4] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //       buf[5] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //       buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //       buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //       buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //       buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //       break;

  //     default:
  //       break;
  //   }

  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 1,1 ->  0x101   2,2 ->0x202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */

  // DecodeFuncMap["HEXSTRSLInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   int64_t res = 0;
  //   uint8_t buf_temp[8];
  //   switch (param.count) {
  //     case 2:
  //       for (auto i = 0; i < 1; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = buf_temp[0];
  //       break;
  //     case 4:
  //       for (auto i = 0; i < 2; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = ((int16_t)buf_temp[1] << 8 | (int16_t)buf_temp[0]);
  //       break;
  //     case 8:
  //       for (auto i = 0; i < 4; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = ((int32_t)buf_temp[3] << 24 | (int32_t)buf_temp[2] << 16 | (int32_t)buf_temp[1] << 8 | (int32_t)buf_temp[0]);
  //       break;
  //     case 16:
  //       for (auto i = 0; i < 8; i++) {
  //         uint8_t a = uint8_t(TwoHexCharToChar(buf[2 * i], buf[2 * i + 1]));
  //         buf_temp[i] = a;
  //       }
  //       res = ((int64_t)buf_temp[7] << 56 | (int64_t)buf_temp[6] << 48 | (int64_t)buf_temp[5] << 40 | (int64_t)buf_temp[4] << 32 | (int64_t)buf_temp[3] << 24
  //       |
  //              (int)buf_temp[2] << 16 | (int)buf_temp[1] << 8 | (int)buf_temp[0]);
  //       break;

  //     default:
  //       break;
  //   }
  //   value = (int64_t)res;
  //   return 0;
  // };

  // /**
  //  * @brief UBInt16 16位无符号整型（大端）
  //  * @example 1,1 ->  0x101   2,2 ->0x202
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为两个字节大小的整数
  //  */
  // DecodeFuncMap["HexDirect"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   // value = (int64_t)((int)buf[3] << 24 | (int)buf[2] << 16 | (int)buf[1]
  //   // << 8 | (int)buf[0]);
  //   std::string val;
  //   auto test = [&](char a) {
  //     std::string o;
  //     if (a >= 0 && a <= 9) {
  //       o = char(0x30 + a);
  //     } else if (a >= 0xA && a <= 0xF) {
  //       o = ('A' + (a - 0xA));
  //     }
  //     return o;
  //   };

  //   for (auto i = 0; i < param.count; i++) {
  //     char l = buf[i] & 0x0F;
  //     char h = (buf[i] & 0xF0) >> 4;
  //     std::string o;
  //     o += test(h);
  //     o += test(l);
  //     val += o;
  //   }
  //   value = (std::string)val;
  //   return 0;
  // };
  // DecodeFuncMap["JKQFloat30"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   // 编解码功能
  //   if (buf == nullptr) return -1;
  //   // value = (int64_t)((int)buf[0] << 24 | (int)buf[1] << 16 | (int)buf[2]
  //   // << 8 | (int)buf[3]);
  //   int16_t val_temp = 0;
  //   float targetValue = 0;
  //   val_temp = buf[0] | ((buf[1] & 0x7F) << 8);
  //   int8_t signValue = 1;
  //   //取符号位
  //   if ((buf[1] & 0x80) == 0x80) {  //表示负
  //     signValue = -1;
  //   }
  //   if (buf[2] == 0x01) {
  //     targetValue = val_temp * 0.01 * signValue;
  //   } else {
  //     targetValue = val_temp * 0.1 * signValue;
  //   }
  //   value = (double)targetValue;
  //   return 0;
  // };

  // EncodeFuncMap["HSBInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSBInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //   buf[2] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[3] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSBInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //   buf[2] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //   buf[3] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //   buf[4] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //   buf[5] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //   buf[6] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[7] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSBInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = Asciival(((std::get<0>(value) >> 56) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value) >> 56) & 0x0F);
  //   buf[2] = Asciival(((std::get<0>(value) >> 48) >> 4) & 0x0F);
  //   buf[3] = Asciival((std::get<0>(value) >> 48) & 0x0F);
  //   buf[4] = Asciival(((std::get<0>(value) >> 40) >> 4) & 0x0F);
  //   buf[5] = Asciival((std::get<0>(value) >> 40) & 0x0F);
  //   buf[6] = Asciival(((std::get<0>(value) >> 32) >> 4) & 0x0F);
  //   buf[7] = Asciival((std::get<0>(value) >> 32) & 0x0F);
  //   buf[8] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //   buf[9] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //   buf[10] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //   buf[11] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //   buf[12] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //   buf[13] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //   buf[14] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[15] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSLInt8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSLInt16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //   buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //   buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSLInt32"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[6] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //   buf[7] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //   buf[4] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //   buf[5] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //   buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //   buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //   buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };
  // EncodeFuncMap["HSLInt64"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[14] = Asciival(((std::get<0>(value) >> 56) >> 4) & 0x0F);
  //   buf[15] = Asciival((std::get<0>(value) >> 56) & 0x0F);
  //   buf[12] = Asciival(((std::get<0>(value) >> 48) >> 4) & 0x0F);
  //   buf[13] = Asciival((std::get<0>(value) >> 48) & 0x0F);
  //   buf[10] = Asciival(((std::get<0>(value) >> 40) >> 4) & 0x0F);
  //   buf[11] = Asciival((std::get<0>(value) >> 40) & 0x0F);
  //   buf[8] = Asciival(((std::get<0>(value) >> 32) >> 4) & 0x0F);
  //   buf[9] = Asciival((std::get<0>(value) >> 32) & 0x0F);
  //   buf[6] = Asciival(((std::get<0>(value) >> 24) >> 4) & 0x0F);
  //   buf[7] = Asciival((std::get<0>(value) >> 24) & 0x0F);
  //   buf[4] = Asciival(((std::get<0>(value) >> 16) >> 4) & 0x0F);
  //   buf[5] = Asciival((std::get<0>(value) >> 16) & 0x0F);
  //   buf[2] = Asciival(((std::get<0>(value) >> 8) >> 4) & 0x0F);
  //   buf[3] = Asciival((std::get<0>(value) >> 8) & 0x0F);
  //   buf[0] = Asciival((std::get<0>(value) >> 4) & 0x0F);
  //   buf[1] = Asciival((std::get<0>(value)) & 0x0F);
  //   return 0;
  // };

  // /**
  //  * @brief BitField
  //  * 取二进制的其中的位：若取单独位，则参数用"offset"表示；若取连续多个位，则参数用"start-end"表示。
  //  * @example BitField(0): 0x17 -> 1 ;BitField(0-2): 0x17 -> 7
  //  * @param buf  输入为8位二进制数据
  //  * @param params 参数格式1：(pos)；格式2：(start,end)
  //  * @param value 生成的值为int64整数
  //  */
  // DecodeFuncMap["BitField"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   int start_, pos_;
  //   uint64_t tempVal_ = 0;
  //   bool multi_ = false;
  //   try {
  //     if (param.params.find('-') != std::string::npos) {
  //       auto res = Split(param.params, "-", 0);
  //       start_ = std::stoi(res[0]);
  //       pos_ = std::stoi(res[1]);
  //       multi_ = true;
  //     } else {
  //       pos_ = std::stoi(param.params);
  //     }
  //   } catch (const std::exception &e) {
  //     std::cerr << e.what() << '\n';
  //     return -1;
  //   }

  //   for (int i = 0; i < param.count; i++) {
  //     tempVal_ |= ((uint64_t)buf[param.count - i - 1]) << (i * 8);
  //   }

  //   if (multi_) {
  //     tempVal_ = tempVal_ >> start_;
  //     tempVal_ = tempVal_ << (param.count * 8 - pos_ - 1 + start_);
  //     tempVal_ = tempVal_ >> (param.count * 8 - pos_ - 1 + start_);
  //     value = (int64_t)tempVal_;
  //   } else {
  //     value = (int64_t)((tempVal_ >> pos_) & 0x01);
  //   }

  //   return 0;
  // };

  // /**
  //  * @brief LecsLenHex  电总长度解析函数
  //  * @example
  //  * @param buf  输入为8位二进制数据，2个字节
  //  * @param params 不需要
  //  * @param value 生成的值为int64整数
  //  */
  // DecodeFuncMap["LecsLenHex"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (param.count != 2) return -1;
  //   uint8_t check = 0;
  //   uint16_t sum = 0;
  //   uint16_t b_byte = 0;
  //   uint16_t l_byte = 0;
  //   b_byte = buf[0];
  //   l_byte = buf[1];
  //   sum = b_byte >> 4;
  //   check = (b_byte & 0x0F) + (l_byte >> 4) + (l_byte & 0x0F);
  //   check = (~(check % 16) + 1) & 0x0F;
  //   if (check != sum) return -1;
  //   value = (int64_t)((b_byte & 0x0F) * 256 + l_byte);
  //   return 0;
  // };

  // /**
  //  * @brief LecsLen  电总长度解析函数
  //  * @example
  //  * @param buf  输入为ascii码数据，4个字节
  //  * @param params 不需要
  //  * @param value 生成的值为int64整数
  //  */
  // DecodeFuncMap["LecsLen"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (param.count != 4) return -1;

  //   uint8_t check = 0;
  //   uint16_t sum = 0;
  //   uint16_t b_byte = 0;
  //   uint16_t l_byte = 0;
  //   b_byte = TwoHexCharToChar(buf[0], buf[1]);
  //   l_byte = TwoHexCharToChar(buf[2], buf[3]);
  //   sum = b_byte >> 4;
  //   check = (b_byte & 0x0F) + (l_byte >> 4) + (l_byte & 0x0F);
  //   check = (~(check % 16) + 1) & 0x0F;
  //   if (check != sum) return -1;
  //   value = (int64_t)((b_byte & 0x0F) * 256 + l_byte);
  //   return 0;
  // };
  // EncodeFuncMap["LecsLen"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   int data = std::get<0>(value);
  //   unsigned char l_byte = data & 0xFF;
  //   unsigned char b_byte = (data & 0xFF00) >> 8;
  //   unsigned char check = 0;
  //   check = (b_byte & 0x0F) + (l_byte >> 4) + (l_byte & 0x0F);
  //   check = (~(check % 16) + 1) & 0x0F;

  //   buf[0] = check > 9 ? check + 0x37 : check + 0x30;
  //   buf[1] = (b_byte & 0x0F) > 9 ? (b_byte & 0x0F) + 0x37 : (b_byte & 0x0F) + 0x30;
  //   buf[2] = (l_byte >> 4) > 9 ? (l_byte >> 4) + 0x37 : (l_byte >> 4) + 0x30;
  //   buf[3] = (l_byte & 0x0F) > 9 ? (l_byte & 0x0F) + 0x37 : (l_byte & 0x0F) + 0x30;
  //   return 0;
  // };
  // /**
  //  * @brief SantakStr
  //  * 将输入数据指定范围内（start，end）的空格字符都替换为replace_char
  //  * @example  SantakStr(1,4,6): 0x31 20 32 20 33 20 34 -> 0x31 36 32 36 33
  //  * @param buf  输入为字符数组，组成字符串
  //  * @param params 参数格式：(start, end, replace_char)
  //  * @param value 生成的值为字符串
  //  */
  // DecodeFuncMap["SantakStr"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   auto ps = Split(param.params, ",", 0);
  //   try {
  //     int start = std::stoi(ps[0]);
  //     int end = std::stoi(ps[1]);
  //     std::string rep_str = ps[2];
  //     --start;
  //     if (start < 0) {
  //       start = 0;
  //     }
  //     std::string result;
  //     for (int i = start; i < end + 1; i++) {
  //       result += buf[i];
  //     }
  //     result = Replace(result, " ", rep_str);
  //     value = result;
  //     return 0;
  //   } catch (...) {
  //     return -1;
  //   }
  // };
  // /**
  //  * @brief FloatStr  将字符串浮点数转化为float
  //  * @example  FloatStr: "1.2" -> 1.2
  //  * @param buf  输入为字符数组，组成字符串
  //  * @param params 不需要
  //  * @param value 生成的值为浮点数
  //  */
  // DecodeFuncMap["FloatStr"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   std::string src;
  //   for (int i = 0; i < param.count; i++) {
  //     src.push_back(buf[i]);
  //   }
  //   if (src == "") return -1;
  //   value = std::atof(src.c_str());

  //   return 0;
  // };
  // /**
  //  * @brief IntStr  将字符串整数数转化为int64
  //  * @example  FloatStr: "1" -> 1
  //  * @param buf  输入为字符数组，组成字符串
  //  * @param params 不需要
  //  * @param value 生成的值为int64
  //  */
  // DecodeFuncMap["IntStr"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   std::string src;
  //   for (int i = 0; i < param.count; i++) {
  //     src.push_back(buf[i]);
  //   }
  //   try {
  //     value = (int64_t)std::stoi(src);
  //   } catch (const std::exception &e) {
  //     std::cerr << e.what() << '\n';
  //     return -1;
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief BytesOneInt
  //  * santa函数，输入二进制字符串，如”1010"，输出对应的int数值
  //  * @example  BytesOneInt(1): "1100" -> 1 ；BytesOneInt(1,3): "1100" -> 6
  //  * @param buf  输入为字符数组，组成字符串
  //  * @param params 参数格式1：(pos)；参数格式2：(start,end)
  //  * @param value 生成的值为int64
  //  */
  // DecodeFuncMap["BytesOneInt"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (param.params == "") return -1;

  //   if (param.params.find(',') != std::string::npos) {
  //     auto param_vec = Split(param.params, ",", 0);
  //     int64_t res = 0;
  //     try {
  //       int start = std::stoi(param_vec[0]), end = std::stoi(param_vec[1]);
  //       for (int i = start - 1; i < end - start + 1; i++) {
  //         if (buf[i]) {
  //           res |= (int64_t)0x01 << end - start - i;
  //         }
  //       }
  //       value = res;
  //     } catch (const std::exception &e) {
  //       std::cerr << e.what() << '\n';
  //       return -1;
  //     }
  //   } else {
  //     try {
  //       value = (int64_t)buf[std::stoi(param.params) - 1];
  //     } catch (const std::exception &e) {
  //       std::cerr << e.what() << '\n';
  //       return -1;
  //     }
  //   }
  //   return 0;
  // };

  // /**
  //  * @brief HexStrBitStruct  16进制字符串，取其中的bit
  //  * @example  HexStrBitStruct(0): "05" -> 1；HexStrBitStruct(1): "05" ->
  //  * 0；HexStrBitStruct(2): "05" -> 1；HexStrBitStruct(0-2): "05" -> 5
  //  * @param buf  输入为字符数组，组成字符串
  //  * @param params 参数格式1：(pos)；参数格式2：(start-end)
  //  * @param value 生成的值为int64
  //  */
  // DecodeFuncMap["HexStrBitStruct"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   std::string src;
  //   for (int i = 0; i < param.count; i++) {
  //     src.push_back(buf[i]);
  //   }
  //   uint32_t val = 0;
  //   sscanf(src.c_str(), "%x", &val);
  //   if (param.params.find('-') != std::string::npos) {
  //     auto param_vec = Split(param.params, "-", 0);
  //     try {
  //       int start = std::stoi(param_vec[0]), end = std::stoi(param_vec[1]);
  //       val = val >> start;
  //       val = val << (32 - end - 1 + start);
  //       val = val >> (32 - end - 1 + start);
  //       value = (int64_t)val;
  //     } catch (const std::exception &e) {
  //       std::cerr << e.what() << '\n';
  //       return -1;
  //     }
  //   } else {
  //     try {
  //       value = (int64_t)(val >> std::stoi(param.params)) | 0x01;
  //     } catch (const std::exception &e) {
  //       std::cerr << e.what() << '\n';
  //       return -1;
  //     }
  //   }
  //   return 0;
  // };
  // /**
  //  * @brief IsEqual  判断是否相等，相等输入1，反之输出0
  //  * @example  IsEqual(200, B): 0xC8 -> 1
  //  * @param buf  输入为字符数组，组成字符串
  //  * @param params 参数格式：（data, B/L） ；data支持长度：1、2、4、8
  //  * ；B：大端，L：小端
  //  * @param value 生成的值为0或1
  //  */

  // DecodeFuncMap["IsEqual"] = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //   if (param.params.find(',') != std::string::npos) {
  //     auto param_vec = Split(param.params, ",", 0);
  //     int input = 0;
  //     try {
  //       input = std::stoi(param_vec[0]);
  //     } catch (const std::exception &e) {
  //       std::cerr << e.what() << '\n';
  //       return -1;
  //     }

  //     int tempVal_ = 0;
  //     if (param_vec[1] == "B") {
  //       for (int i = 0; i < param.count; i++) {
  //         tempVal_ |= ((uint64_t)buf[param.count - i - 1]) << (i * 8);
  //       }
  //     } else {
  //       for (int i = 0; i < param.count; i++) {
  //         tempVal_ |= ((uint64_t)buf[i]) << (i * 8);
  //       }
  //     }
  //     if (tempVal_ == input) {
  //       value = (int64_t)1;
  //     } else {
  //       value = (int64_t)0;
  //     }
  //   } else {
  //     return -1;
  //   }
  //   return 0;
  // };
  // EncodeFuncMap["SBBit8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SBBit16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SLBit8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SLBit16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SBBitField8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SBBitField16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value) >> 8;
  //   buf[1] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SLBitField8"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["SLBitField16"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 0) return -1;
  //   buf[1] = std::get<0>(value) >> 8;
  //   buf[0] = std::get<0>(value);
  //   return 0;
  // };
  // EncodeFuncMap["AsciiToHex"] = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //   // 编解码功能
  //   if (value.index() != 2) return -1;
  //   std::string data = std::get<2>(value);
  //   for (auto i = 0; i < param.count / 2; i++) {
  //     int high = data[2 * i], low = data[2 * i + 1];
  //     if (high >= 0x30 && high <= 0x39) {
  //       high = high - 0x30;
  //     } else if (high >= 0x41 && high <= 0x46) {
  //       high = high - 0x41 + 10;
  //     }
  //     if (low >= 0x30 && low <= 0x39) {
  //       low = low - 0x30;
  //     } else if (low >= 0x41 && high <= 0x46) {
  //       low = low - 0x41 + 10;
  //     }

  //     buf[i] = (((high << 4) & 0xF0) | (low & 0x0F));
  //   }
  //   return 0;
  // };
}

EncodeFunc codecmanager::GetEncode(const std::string &name) {
  // if (name == "") return nullptr;
  // std::vector<std::string> args;
  // std::vector<std::string> res = absl::StrSplit(name, "(");
  // std::string funcName;
  // funcName = res[0];
  // if (res[1].size() > 2) {
  //   auto argstr = res[1].substr(0, res[1].size() - 1);
  //   args = absl::StrSplit(argstr, ",");
  // }

  // if (EncodeFuncMap.find(name) != EncodeFuncMap.end()) {
  //   return EncodeFuncMap[name](args);
  // }

  // try {
  //   return EncodeFuncMap.at(name);
  // } catch (const std::exception &e) {
  //   std::cerr << e.what() << '\n';
  // }
  return nullptr;
}

DecodeFunc codecmanager::GetDecode(const std::string &name) {
  if (name == "") return nullptr;

  std::vector<std::string_view> params = absl::StrSplit(name, absl::ByAnyChar(R"((,)-（，）"“”)"), absl::SkipEmpty());

  if (params.size() <= 0) return nullptr;

  std::string funcName = std::string(params[0]);

  if (DecodeFuncMap.find(funcName) != DecodeFuncMap.end()) {
    return DecodeFuncMap[funcName](params);
  }
  // int funcSec = 0;
  // for (int i = 0; i < params.size(); i++) {
  //   if (DecodeFuncMap.find((std::string)params[i]) != DecodeFuncMap.end()) {
  //     funcSec = i;
  //   }
  // }
  // if (!funcSec) {
  //   std::string funcName = std::string(params[0]);

  //   return DecodeFuncMap[funcName](params);
  // }
  // else {
  //   std::vector<std::string_view> spt_3 =
  //       absl::StrSplit(absl::StripAsciiWhitespace((std::string)params[funcSec + 1]), absl::ByAnyChar(R"()）)"), absl::SkipEmpty());

  //   auto func1 = DecodeFuncMap[(std::string)params[0]](params);
  //   auto func2 = DecodeFuncMap[(std::string)params[funcSec]](params);
  //   auto bf = [func1, func2](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
  //     func1(buf, param, value);
  //     std::string src = std::get<std::string>(value);
  //     const uint8_t *buff = (const uint8_t *)(src.c_str());
  //     CodecParam param2;
  //     param2.count = src.size();
  //     func2(buff, param2, value);
  //   };

  //   return bf;
  // }

  return nullptr;
}
inline static uint8_t *PreOffset(const CodecParam &param, const uint8_t *buf, uint64_t &tmpVal) {
  uint8_t *valBuffer = (uint8_t *)(&tmpVal);

  valBuffer[0] = buf[param.offset + 0];
  valBuffer[1] = buf[param.offset + 1];
  valBuffer[2] = buf[param.offset + 2];
  valBuffer[3] = buf[param.offset + 3];
  valBuffer[4] = buf[param.offset + 4];
  valBuffer[5] = buf[param.offset + 5];
  valBuffer[6] = buf[param.offset + 6];
  valBuffer[7] = buf[param.offset + 7];

  tmpVal = (tmpVal >> param.bitoffset) & ((1 << param.bitcount) - 1);

  return valBuffer;
}
}  // namespace codec
}  // namespace drivers