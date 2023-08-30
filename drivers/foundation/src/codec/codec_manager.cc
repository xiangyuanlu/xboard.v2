
#include "codec_manager.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_format.h>
#include <absl/strings/str_replace.h>
#include <absl/strings/str_split.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <util.h>

#include <cstring>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string_view>

#include "log/log.h"
namespace drivers {
namespace codec {

inline static uint8_t *PreOffset(const CodecParam &param, const uint8_t *buf, uint64_t &tmpVal) {
  // not support little endian buf
  uint8_t *valBuffer = (uint8_t *)(&tmpVal);

  valBuffer[0] = buf[param.offset + 0];
  valBuffer[1] = buf[param.offset + 1];
  valBuffer[2] = buf[param.offset + 2];
  valBuffer[3] = buf[param.offset + 3];
  valBuffer[4] = buf[param.offset + 4];
  valBuffer[5] = buf[param.offset + 5];
  valBuffer[6] = buf[param.offset + 6];
  valBuffer[7] = buf[param.offset + 7];
  tmpVal = htobe64(tmpVal);  // exchange byte-order
  tmpVal = tmpVal >> param.bitoffset;
  tmpVal = be64toh(tmpVal);  // restore

  return valBuffer;
}
inline static int64_t ToInt(const IntDoubleString &value) {
  if (value.index() > 1) return -1;
  int64_t valInt;
  if (value.index() == 0) {
    valInt = std::get<0>(value);
  } else {
    valInt = std::roundl(std::get<1>(value));
  }
  return valInt;
}
inline static double ToFloat(const IntDoubleString &value) {
  if (value.index() > 1) return -1;
  double valInt;
  if (value.index() == 0) {
    valInt = std::get<0>(value);

  } else {
    valInt = std::get<1>(value);
  }
  return valInt;
}
inline static IntDoubleString JsonParser(const std::vector<std::string_view> &params, const uint8_t *buf, const int &size) {
  IntDoubleString value;
  std::string jsonData;
  for (int i = 0; i < size; i++) {
    jsonData += buf[i];
  }

  // params为空的时候将整个json字符串返回
  if (params.size() == 0) {
    return jsonData;
  }

  try {
    nlohmann::json js = nlohmann::json::parse(jsonData);

    for (const auto &param : params) {
      // is array?
      if (param.find("[") != std::string::npos) {
        auto str = (std::string)(param.substr(0, param.find("[")));
        std::string index_str;

        auto index = param[param.find("[") + 1];
        index_str.push_back(index);
        index = std::stoi(index_str);
        if (js.find(str) == js.end()) {
          value = "Not exist";
          return value;
        }
        if (js[str].is_array()) {
          int i = 0;
          for (const auto &j : js[str]) {
            if (i == index) {
              js = j;
              break;
            }
            ++i;
          }
          // js = js[str][index];
          continue;
        }
      }
      // is exist?
      if (js.find(param) == js.end()) {
        value = "Not exist";
        return value;
      }
      // is object?
      if (js[std::string(param)].is_object()) {
        js = js[std::string(param)];
        continue;
      }
      // is number ?
      if (js[std::string(param)].is_number_integer()) {
        value = (int64_t)js[std::string(param)];
        return value;
      }
      // is float?
      if (js[std::string(param)].is_number_float()) {
        value = (double)js[std::string(param)];
        return value;
      }
      // is string?
      if (js[std::string(param)].is_string()) {
        value = (std::string)js[std::string(param)];
        return value;
      }
    }
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    value = "json format error";
    return value;
  }
  value = "Type do not match";
  return value;
}

inline static int DacJsonParser(
  const std::vector<std::string_view> &params,
  const uint8_t *buf,
  const int &size,
  IntDoubleString &value)
{
  std::string jsonData;
  for (int i = 0; i < size; i++) {
    jsonData += buf[i];
  }

  try {
    nlohmann::json js = nlohmann::json::parse(jsonData);

    for (int i = 0; i < params.size(); ++i) {
      // is array?
      auto param = params[i];
      if (param.find("[") != std::string::npos) {
        auto str = (std::string)(param.substr(0, param.find("[")));
        if (js.find(str) == js.end()) {
          value = "Not exist";
          return -1;
        }
        std::vector<std::string_view> substrs = absl::StrSplit(param, absl::ByAnyChar(R"([])"), absl::SkipEmpty());
        if (substrs.size() != 2) {
          value = "Params error";
          return -1;
        }

        if (js[str].is_array()) {
          if (substrs[1] == "@last") {
            int size = js[str].size();
            if (size == 0) {
              value = jsonData;
              return -1;
            }
            js = js[str][size - 1];
          } else {
            int i = 0;
            int index = 0;
            absl::SimpleAtoi(substrs[1], &index);
            for (const auto &j : js[str]) {
              if (i == index) {
                js = j;
                break;
              }
              ++i;
            }
          }
          continue;
        }
      }
      // is exist?
      if (js.find(param) == js.end()) {
        value = "Not exist";
        return -1;
      }
      // is object?
      if (js[std::string(param)].is_object()) {
        js = js[std::string(param)];
        continue;
      }
      // is number ?
      if (js[std::string(param)].is_number_integer()) {
        value = (int64_t)js[std::string(param)];
        return 0;
      }
      // is float?
      if (js[std::string(param)].is_number_float()) {
        value = (double)js[std::string(param)];
        return 0;
      }
      // is string?
      if (js[std::string(param)].is_string()) {
        auto strValue = (std::string)js[std::string(param)];
        // 对字符串分割
        if (i < params.size() - 1) {
          std::vector<std::string_view> substr_indexs = absl::StrSplit(params[params.size()-1], absl::ByAnyChar(R"({@})"), absl::SkipEmpty());
          if (substr_indexs.size() != 2) {
            value = "Params error";
            return -1;
          }
          int pos = 0;
          int len = 0;
          absl::SimpleAtoi(substr_indexs[0], &pos);
          absl::SimpleAtoi(substr_indexs[1], &len);
          strValue = strValue.substr(pos, len);
        }
        value = strValue;
        return 0;
      }
    }
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    value = "json format error";
    return -1;
  }
  value = "Type do not match";
  return -1;
}

static int DacCustomParser(
  const std::vector<std::string_view> &params,
  const uint8_t *buf,
  const int &size,
  IntDoubleString &value)
{
  if (params.size() != 1) {
    value = "Params error";
    return -1;
  }

  std::string jsonData;
  for (int i = 0; i < size; i++) {
    jsonData += buf[i];
  }

  try {
    nlohmann::json js = nlohmann::json::parse(jsonData);
    auto param = params[0];
    int64_t res = 0;
    if (param == "invalid_card_alarm" || param == "expired_card_alarm" || param == "illegal_card_alarm") {
      auto recordJs = js["data"]["record"];
      if (recordJs.size() > 0) {
        auto lastRecordJs = recordJs[recordJs.size() - 1];
        auto type = lastRecordJs["type"].get<int>();
        res = (type == -2 || type == -1) ? 1 : 0;
        value = res;
      } else {
        value = (int64_t)0;
      }
    } else if (param == "door_contact_alarm" || param == "door_lock_alarm" || param == "abnormal_open_alarm") {
      auto alarmJs = js["data"]["alarm"];
      if (alarmJs.size() > 0) {
        auto lastAlarmJs = alarmJs[alarmJs.size() - 1];
        auto type = lastAlarmJs["type"].get<int>();
        if (param == "abnormal_open_alarm") {
          res = type == 1 ? 1 : 0;
          value = res;
        } else {
          res = (type == 0 || type == 2 || type == 3) ? 1 : 0;
          value = res;
        }
      } else {
        value = (int64_t)0;
      }
    } else if (param == "door_contact_state" || param == "door_lock_state") {
      auto doorStateJs = js["data"];
      if (doorStateJs.size() > 0) {
        for (const auto& dsJs : doorStateJs) {
          auto state = dsJs["state"].get<int>();
          auto status = dsJs["status"].get<int>();
          if (state == 0 /*打开*/ || status == 1 /*常开*/) {
            res = 1;
            break;
          }
        }
        value = res;
      }
    }
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    value = "json format error";
    return -1;
  }
  value = "Type do not match";
  return -1;
}

codecmanager &codecmanager::GetInstance() {
  static codecmanager codecmgr;
  return codecmgr;
}
codecmanager::codecmanager() { Init(); }
codecmanager::~codecmanager() {}

EncodeFunc codecmanager::GetEncode(const std::string &name) {
  if (name == "") return nullptr;

  std::vector<std::string_view> params = absl::StrSplit(name, absl::ByAnyChar(R"((,)-（，）"“”)"), absl::SkipEmpty());

  if (params.size() <= 0) return nullptr;

  std::string funcName = std::string(params[0]);

  if (EncodeFuncMap.find(funcName) != EncodeFuncMap.end()) {
    return EncodeFuncMap[funcName](params);
  }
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

  return nullptr;
}

void codecmanager::Init() {
  EncodeFuncMap["Dummy"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int { return 0; };
    return bf;
  };

  /**
   * @brief UBInt8 8位无符号整型（大端）
   * @example 1 ->  0x01,  257 -> 0x01
   * @param value 输入的值为整数，只取最后一个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["UBInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);

      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief UBInt8 8位无符号整型（大端）
   * @example 1 ->  0x01,  257 -> 0x01
   * @param value 输入的值为整数，只取最后一个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["StrDecToHEX"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    int ByteLen = -1;

    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "String")) {
        continue;
      }
      if (ByteLen <= 0) {
        absl::SimpleAtoi(arg, &ByteLen);
      }
    }
    if (ByteLen < 0) {
      ByteLen = 0;
    }
    auto bf = [ByteLen](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      int64_t tempValue = 0;
      switch (value.index()) {
        case 0:
          tempValue = std::get<0>(value);
          break;
        case 1:
          tempValue = std::get<1>(value);
          break;
        case 2: {
          auto val = std::get<2>(value);
          try {
            tempValue = std::stoi(val);
          } catch (...) {
            return -1;
          }
          break;
        }

        default:
          break;
      }

      //转16进制字符串
      std::stringstream ss;
      ss << std::hex << tempValue;
      std::string hexValue = "";
      ss >> hexValue;
      int Len = ByteLen;

      // 长度不足补0
      int i = 0;
      if (hexValue.size() < Len) {
        for (i = 0; i < Len - hexValue.size(); i++) {
          buf[i] = 0x30;
        }
      }

      for (auto c : hexValue) {
        if (c > 65) {
          c = c - 32;
        }

        buf[i] = c;
        i++;
      }
      return 0;
    };

    return bf;
  };

  /**
   * @brief UBInt16 16位无符号整型（大端）
   * @example 0x101 -> 1,1   0x202 -> 2,2
   * @param value 输入的值为整数，只取最后两个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["UBInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 8;
      buf[1] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief UBInt24 24位无符号整型（大端）
   * @example 0x10101 -> 1,1,1   0x20202 -> 2,2,2
   * @param value 输入的值为整数，只取最后三个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["UBInt24"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);

      buf[0] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[2] = valInt;

      return 0;
    };

    return bf;
  };
  /**
   * @brief UBInt32 32位无符号整型（大端）
   * @example 0x1010101 -> 1,1,1，1  0x20202 -> 2,2,2，2
   * @param value 输入的值为整数，只取最后四个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["UBInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);

      buf[0] = valInt >> 24;
      buf[1] = valInt >> 16;
      buf[2] = valInt >> 8;
      buf[3] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief UBInt64 64位无符号整型（大端）
   * @example 0x101010101010101 -> 1,1,1，1，1,1,1，1  0x20202020202 ->
   * 2,2,2，2，2,2,2，2
   * @param value 输入的值为整数，只取最后八个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["UBInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);

      buf[0] = valInt >> 56;
      buf[1] = valInt >> 48;
      buf[2] = valInt >> 40;
      buf[3] = valInt >> 32;
      buf[4] = valInt >> 24;
      buf[5] = valInt >> 16;
      buf[6] = valInt >> 8;
      buf[7] = valInt;
      return 0;
    };

    return bf;
  };

  /**
   * @brief ULInt8 8位无符号整型（小端）
   * @example  1-> 0x01
   * @param value 输入的值为整数，只取最后一个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["ULInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);

      buf[0] = valInt;
      return 0;
    };

    return bf;
  };

  /**
   * @brief ULInt16 16位无符号整型（小端）
   * @example  258 -> 0x02 01
   * @param value 输入的值为整数，只取最后两个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["ULInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);

      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief ULInt24 24位无符号整型（小端）
   * @example 66051   ->  0x03 02 01
   * @param value 输入的值为整数，只取最后3个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["ULInt24"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief ULInt32 32位无符号整型（小端）
   * @example 16909060   ->  0x04 03 02 01
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["ULInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[3] = valInt >> 24;
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief ULInt64 64位无符号整型（小端）
   * @example 72623859790382856   ->  0x08 07 06 05 04 03 02 01
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */

  EncodeFuncMap["ULInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[7] = valInt >> 56;
      buf[6] = valInt >> 48;
      buf[5] = valInt >> 40;
      buf[4] = valInt >> 32;
      buf[3] = valInt >> 24;
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt8 8位有符号整型（大端）
   * @example -120   ->  0x88
   * @param value 输入的值为整数，只取最后1个字节
   * @param params 不需要
   * @param buf 生成的1位二进制数据
   */

  EncodeFuncMap["SBInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt16 16位有符号整型（大端）
   * @example -30719   ->  0x88 01
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的2位二进制数据
   */

  EncodeFuncMap["SBInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 8;
      buf[1] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt24 24位有符号整型（大端）
   * @example -8388351   ->  0x80 01 01
   * @param value 输入的值为整数，只取最后3个字节
   * @param params 不需要
   * @param buf 生成的3位二进制数据
   */

  EncodeFuncMap["SBInt24"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[2] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt32 32位有符号整型（大端）
   * @example -2147483647   ->  0x80 00 00 01
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的4位二进制数据
   */

  EncodeFuncMap["SBInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 24;
      buf[1] = valInt >> 16;
      buf[2] = valInt >> 8;
      buf[3] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt64 64位有符号整型（大端）
   * @example -9223372036854775807   ->  0x80 00 00 00 00 00 00 01
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */

  EncodeFuncMap["SBInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 56;
      buf[1] = valInt >> 48;
      buf[2] = valInt >> 40;
      buf[3] = valInt >> 32;
      buf[4] = valInt >> 24;
      buf[5] = valInt >> 16;
      buf[6] = valInt >> 8;
      buf[7] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt8 8位有符号整型（小端）
   * @example -120   ->  0x88
   * @param value 输入的值为整数，只取最后1个字节
   * @param params 不需要
   * @param buf 生成的1位二进制数据
   */

  EncodeFuncMap["SLInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt16 16位有符号整型（小端）
   * @example -30719   ->  0x01 88
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的2位二进制数据
   */

  EncodeFuncMap["SLInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt24 24位有符号整型（小端）
   * @example -8388351   ->  0x01 01 80
   * @param value 输入的值为整数，只取最后3个字节
   * @param params 不需要
   * @param buf 生成的3位二进制数据
   */

  EncodeFuncMap["SLInt24"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt32 32位有符号整型（小端）
   * @example -2147483647   ->  0x01 00 00 80
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的4位二进制数据
   */

  EncodeFuncMap["SLInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[3] = valInt >> 24;
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt64 64位有符号整型（小端）
   * @example -9223372036854775807   ->  0x01 00 00 00 00 00 00 80
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */

  EncodeFuncMap["SLInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[7] = valInt >> 56;
      buf[6] = valInt >> 48;
      buf[5] = valInt >> 40;
      buf[4] = valInt >> 32;
      buf[3] = valInt >> 24;
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief BB30
   * @example "1039"   ->  0x31 30 33 39
   * @param value 输入的值为字符串，输出16进制
   * @param params 需要传入运算数据长度
   * @param buf 生成的16进制
   */

  EncodeFuncMap["BB30"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 2) return -1;
      std::string res = std::get<2>(value);
      int prt[256];
      for (auto i = 0; i < 2 * param.count; i++) {
        prt[i] = int(res[i]);
        buf[i] = (uint8_t)(prt[i] | 0x30);
      }
      return 0;
    };
    return bf;
  };
  /**
   * @brief HEXSTRBFloat32 字符串浮点数转化为16进制（大端）
   * @example -12.5  ->  0x43 31 34 38 30 30 30 30
   * @param value 输入的值为浮点数字符串
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HEXSTRBFloat32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      float fval = valInt;
      int val = *(int *)&fval;
      uint8_t mmp[8];
      mmp[0] = val >> 24;
      mmp[1] = val >> 16;
      mmp[2] = val >> 8;
      mmp[3] = val;

      int8_t tmp[20];
      tmp[0] = mmp[0] >> 4;
      tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
      tmp[2] = mmp[1] >> 4;
      tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
      tmp[4] = mmp[2] >> 4;
      tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
      tmp[6] = mmp[3] >> 4;
      tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;

      for (auto i = 0; i < 8; i++) {
        buf[i] = (uint8_t)HexTOChar(tmp[i]);
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRBFloat32 字符串浮点数转化为16进制（小端）
   * @example -12.5  ->  0x30 30 30 30 34 38 43 31
   * @param value 输入的值为浮点数字符串
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HEXSTRLFloat32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      float fval = valInt;
      int val = *(int *)&fval;

      uint8_t mmp[8];
      mmp[3] = val >> 24;
      mmp[2] = val >> 16;
      mmp[1] = val >> 8;
      mmp[0] = val;

      uint8_t tmp[20];
      tmp[0] = mmp[0] >> 4;
      tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
      tmp[2] = mmp[1] >> 4;
      tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
      tmp[4] = mmp[2] >> 4;
      tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
      tmp[6] = mmp[3] >> 4;
      tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;

      for (auto i = 0; i < 8; i++) {
        buf[i] = (uint8_t)HexTOChar(tmp[i]);
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRBFloat64 字符串浮点数转化为16进制
   * @example -3145728 ->  0x43 31 34 38 30 30 30 30 30 30 30 30 30 30 30 30
   * @param value 输入的值为浮点数字符串
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HEXSTRBFloat64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      double fval = valInt;
      int64_t val = *(int64_t *)&fval;

      uint8_t mmp[8];
      mmp[0] = val >> 56;
      mmp[1] = val >> 48;
      mmp[2] = val >> 40;
      mmp[3] = val >> 32;
      mmp[4] = val >> 24;
      mmp[5] = val >> 16;
      mmp[6] = val >> 8;
      mmp[7] = val;

      int8_t tmp[20];
      tmp[0] = mmp[0] >> 4;
      tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
      tmp[2] = mmp[1] >> 4;
      tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
      tmp[4] = mmp[2] >> 4;
      tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
      tmp[6] = mmp[3] >> 4;
      tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;
      tmp[8] = mmp[4] >> 4;
      tmp[9] = ((uint8_t)(mmp[4] << 4)) / 16;
      tmp[10] = mmp[5] >> 4;
      tmp[11] = ((uint8_t)(mmp[5] << 4)) / 16;
      tmp[12] = mmp[6] >> 4;
      tmp[13] = ((uint8_t)(mmp[6] << 4)) / 16;
      tmp[14] = mmp[7] >> 4;
      tmp[15] = ((uint8_t)(mmp[7] << 4)) / 16;

      for (auto i = 0; i < 16; i++) {
        buf[i] = (uint8_t)HexTOChar(tmp[i]);
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRLFloat64 字符串浮点数转化为16进制
   * @example -3145728  ->  0x30 30 30 30 30 30 30 30 30 30 30 30 34 38 43 31
   * @param value 输入的值为浮点数字符串
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HEXSTRLFloat64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      double fval = valInt;
      int64_t val = *(int64_t *)&fval;

      uint8_t mmp[8];
      mmp[7] = val >> 56;
      mmp[6] = val >> 48;
      mmp[5] = val >> 40;
      mmp[4] = val >> 32;
      mmp[3] = val >> 24;
      mmp[2] = val >> 16;
      mmp[1] = val >> 8;
      mmp[0] = val;

      int8_t tmp[20];
      tmp[0] = mmp[0] >> 4;
      tmp[1] = ((uint8_t)(mmp[0] << 4)) / 16;
      tmp[2] = mmp[1] >> 4;
      tmp[3] = ((uint8_t)(mmp[1] << 4)) / 16;
      tmp[4] = mmp[2] >> 4;
      tmp[5] = ((uint8_t)(mmp[2] << 4)) / 16;
      tmp[6] = mmp[3] >> 4;
      tmp[7] = ((uint8_t)(mmp[3] << 4)) / 16;
      tmp[8] = mmp[4] >> 4;
      tmp[9] = ((uint8_t)(mmp[4] << 4)) / 16;
      tmp[10] = mmp[5] >> 4;
      tmp[11] = ((uint8_t)(mmp[5] << 4)) / 16;
      tmp[12] = mmp[6] >> 4;
      tmp[13] = ((uint8_t)(mmp[6] << 4)) / 16;
      tmp[14] = mmp[7] >> 4;
      tmp[15] = ((uint8_t)(mmp[7] << 4)) / 16;

      for (auto i = 0; i < 16; i++) {
        buf[i] = (uint8_t)HexTOChar(tmp[i]);
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief HB
   * @example “313236343839“  ->  0x31 32 36 34 38 39
   * @param value 输入的值为字符串
   * @param params 需要传入计算数据长度
   * @param buf 生成的16进制
   */

  EncodeFuncMap["HB"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 2) return -1;
      std::string res = std::get<2>(value);
      int txtSz = res.size();
      for (auto i = 0; i < param.count; i++) {
        uint8_t hi = 0;
        if (2 * i < txtSz) {
          char c = res[2 * i];
          if (c >= '0' && c <= '9') {
            hi = c - '0';

          } else if (c >= 'a' && c <= 'f') {
            hi = c - 'a' + 10;

          } else if (c >= 'A' && c <= 'F') {
            hi = c - 'A' + 10;
          }
        }
        uint8_t lo = 0;
        if (2 * i + 1 < txtSz) {
          char c = res[2 * i + 1];
          if (c >= '0' && c <= '9') {
            lo = c - '0';

          } else if (c >= 'a' && c <= 'f') {
            lo = c - 'a' + 10;

          } else if (c >= 'A' && c <= 'F') {
            lo = c - 'A' + 10;
          }
        }
        buf[i] = (hi << 4) | lo;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief BH
   * @example 0x31 32   ->  0x33 31 33 32
   * @param value 输入的值为16进制
   * @param params 需要传入计算数据长度
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["BH"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      uint8_t data[256];
      uint8_t prt[256];
      uint8_t mmp[256];
      uint8_t str[256];
      uint8_t tmp[256];
      int num = 0;
      for (auto i = 0; i < param.count; i++) {
        data[i] = valInt >> (8 * i);
      }
      for (auto i = 0; i < (param.count); i++) {
        mmp[i] = data[i] >> 4;
      }
      for (auto i = 0; i < (param.count); i++) {
        prt[i] = ((uint8_t)(data[i] << 4)) / 16;
      }
      for (auto i = 0, j = 0; i < (param.count); i++) {
        str[i] = (uint8_t)HexTOChar(mmp[i]);
        tmp[i] = (uint8_t)HexTOChar(prt[i]);
      }
      for (auto i = 0, j = 0; i < (2 * param.count); i++, j = j + 2) {
        buf[j] = (uint8_t)str[i];
        buf[(2 * param.count - 1 - j)] = (uint8_t)tmp[i];
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSBInt8 8位有符号（大端）
   * @example -120   ->  0x38 38
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HSBInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = Asciival((valInt >> 4) & 0x0F);
      buf[1] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSBInt16 16位有符号（大端）
   * @example -30719   ->  0x38 38 30 31
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HSBInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = Asciival(((valInt >> 8) >> 4) & 0x0F);
      buf[1] = Asciival((valInt >> 8) & 0x0F);
      buf[2] = Asciival((valInt >> 4) & 0x0F);
      buf[3] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSBInt32 32位有符号（大端）
   * @example -2147483647   ->  0x38 30 30 30 30 30 30 31
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HSBInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = Asciival(((valInt >> 24) >> 4) & 0x0F);
      buf[1] = Asciival((valInt >> 24) & 0x0F);
      buf[2] = Asciival(((valInt >> 16) >> 4) & 0x0F);
      buf[3] = Asciival((valInt >> 16) & 0x0F);
      buf[4] = Asciival(((valInt >> 8) >> 4) & 0x0F);
      buf[5] = Asciival((valInt >> 8) & 0x0F);
      buf[6] = Asciival((valInt >> 4) & 0x0F);
      buf[7] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSBInt64 64位有符号（大端）
   * @example -9223372036854775807   ->  0x38 30 30 30 30 30 30 30 30 30 30 30 30 30 30 30
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */
  EncodeFuncMap["HSBInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = Asciival(((valInt >> 56) >> 4) & 0x0F);
      buf[1] = Asciival((valInt >> 56) & 0x0F);
      buf[2] = Asciival(((valInt >> 48) >> 4) & 0x0F);
      buf[3] = Asciival((valInt >> 48) & 0x0F);
      buf[4] = Asciival(((valInt >> 40) >> 4) & 0x0F);
      buf[5] = Asciival((valInt >> 40) & 0x0F);
      buf[6] = Asciival(((valInt >> 32) >> 4) & 0x0F);
      buf[7] = Asciival((valInt >> 32) & 0x0F);
      buf[8] = Asciival(((valInt >> 24) >> 4) & 0x0F);
      buf[9] = Asciival((valInt >> 24) & 0x0F);
      buf[10] = Asciival(((valInt >> 16) >> 4) & 0x0F);
      buf[11] = Asciival((valInt >> 16) & 0x0F);
      buf[12] = Asciival(((valInt >> 8) >> 4) & 0x0F);
      buf[13] = Asciival((valInt >> 8) & 0x0F);
      buf[14] = Asciival((valInt >> 4) & 0x0F);
      buf[15] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSLInt8 8位有符号（小端）
   * @example -120   ->  0x38 38
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */
  EncodeFuncMap["HSLInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = Asciival((valInt >> 4) & 0x0F);
      buf[1] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSLInt16 16位有符号（小端）
   * @example -30719   ->  0x30 31 38 38
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HSLInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
      buf[3] = Asciival((valInt >> 8) & 0x0F);
      buf[0] = Asciival((valInt >> 4) & 0x0F);
      buf[1] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSLInt32 32位有符号（小端）
   * @example -3147483647   ->  0x30 31 30 30 30 30 30 30
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HSLInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[6] = Asciival(((valInt >> 24) >> 4) & 0x0F);
      buf[7] = Asciival((valInt >> 24) & 0x0F);
      buf[4] = Asciival(((valInt >> 16) >> 4) & 0x0F);
      buf[5] = Asciival((valInt >> 16) & 0x0F);
      buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
      buf[3] = Asciival((valInt >> 8) & 0x0F);
      buf[0] = Asciival((valInt >> 4) & 0x0F);
      buf[1] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HSLInt64 64位有符号（小端）
   * @example -9223372036854775807   ->  0x30 31 30 30 30 30 30 30 30 30 30 30 30 30 38 30
   * @param value 输入的值为整数
   * @param params 不需要
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["HSLInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[14] = Asciival(((valInt >> 56) >> 4) & 0x0F);
      buf[15] = Asciival((valInt >> 56) & 0x0F);
      buf[12] = Asciival(((valInt >> 48) >> 4) & 0x0F);
      buf[13] = Asciival((valInt >> 48) & 0x0F);
      buf[10] = Asciival(((valInt >> 40) >> 4) & 0x0F);
      buf[11] = Asciival((valInt >> 40) & 0x0F);
      buf[8] = Asciival(((valInt >> 32) >> 4) & 0x0F);
      buf[9] = Asciival((valInt >> 32) & 0x0F);
      buf[6] = Asciival(((valInt >> 24) >> 4) & 0x0F);
      buf[7] = Asciival((valInt >> 24) & 0x0F);
      buf[4] = Asciival(((valInt >> 16) >> 4) & 0x0F);
      buf[5] = Asciival((valInt >> 16) & 0x0F);
      buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
      buf[3] = Asciival((valInt >> 8) & 0x0F);
      buf[0] = Asciival((valInt >> 4) & 0x0F);
      buf[1] = Asciival((valInt)&0x0F);
      return 0;
    };

    return bf;
  };
  /**
   * @brief AsciiToHex
   * @example “80”   ->  0x80
   * @param value 输入的值为字符串
   * @param params 需要传入计算数据的长度
   * @param buf 生成16进制数据
   */

  EncodeFuncMap["AsciiToHex"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 2) return -1;
      std::string data = std::get<2>(value);
      for (auto i = 0; i < param.count / 2; i++) {
        int high = data[2 * i], low = data[2 * i + 1];
        if (high >= 0x30 && high <= 0x39) {
          high = high - 0x30;
        } else if (high >= 0x41 && high <= 0x46) {
          high = high - 0x41 + 10;
        }
        if (low >= 0x30 && low <= 0x39) {
          low = low - 0x30;
        } else if (low >= 0x41 && high <= 0x46) {
          low = low - 0x41 + 10;
        }

        buf[i] = (((high << 4) & 0xF0) | (low & 0x0F));
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief BFloat32 32位浮点数（大端）
   * @example -12.5   ->  0xC1 48 00 00
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["BFloat32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      float fval = valInt;
      int val = *(int *)&fval;
      buf[0] = val >> 24;
      buf[1] = val >> 16;
      buf[2] = val >> 8;
      buf[3] = val;
      return 0;
    };

    return bf;
  };
  /**
   * @brief BFloat64 64位浮点数（大端）
   * @example -3145728   ->  0xC1 48 00 00 00 00 00 00
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["BFloat64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      double fval = valInt;
      int64_t val = *(int64_t *)&fval;
      buf[0] = val >> 56;
      buf[1] = val >> 48;
      buf[2] = val >> 40;
      buf[3] = val >> 32;
      buf[4] = val >> 24;
      buf[5] = val >> 16;
      buf[6] = val >> 8;
      buf[7] = val;
      return 0;
    };

    return bf;
  };

  /**
   * @brief LFloat32 32位浮点数（小端）
   * @example -12.5   ->  0x00 00 48 C1
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["LFloat32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      float fval = valInt;
      int val = *(int *)&fval;
      buf[0] = val;
      buf[1] = val >> 8;
      buf[2] = val >> 16;
      buf[3] = val >> 24;
      return 0;
    };

    return bf;
  };

  /**
   * @brief LFloat64 64位浮点数（小端）
   * @example -3145728   ->  0x00 00 00 00 00 00 48 C1
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["LFloat64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToFloat(value);
      double fval = valInt;
      int64_t val = *(int64_t *)&fval;
      buf[7] = val >> 56;
      buf[6] = val >> 48;
      buf[5] = val >> 40;
      buf[4] = val >> 32;
      buf[3] = val >> 24;
      buf[2] = val >> 16;
      buf[1] = val >> 8;
      buf[0] = val;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHBInt8 8位有符号整型（最高位0为正，1为负 大端）
   * @example -1   ->  0x81
   * @param value 输入的值为整数，只取最后1个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHBInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      if (valInt >= 0) {
        buf[0] = (valInt);
      } else
        buf[0] = ~((valInt)-1) | 0x80;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHBInt16 16位有符号整型（最高位0为正，1为负 大端）
   * @example -257   ->  0x81 01
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHBInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 8;
      buf[1] = valInt;
      if ((valInt >> 8) == 0) {
        buf[0] = buf[0];
      } else {
        buf[1] = ~(buf[1] - 1);
        buf[0] = (~buf[0]) | 0x80;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHBInt32 32位有符号整型（最高位0为正，1为负 大端）
   * @example -16777217   ->  0x81 00 00 01
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHBInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 24;
      buf[1] = valInt >> 16;
      buf[2] = valInt >> 8;
      buf[3] = valInt;
      if ((valInt >> 24) == 0) {
        buf[0] = buf[0];
      } else {
        buf[3] = ~(buf[3] - 1);
        buf[2] = ~buf[2];
        buf[1] = ~buf[1];
        buf[0] = (~buf[0]) | 0x80;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHBInt64 64位有符号整型（最高位0为正，1为负 大端）
   * @example -72057594037927937   ->  0x81 00 00 00 00 00 00 01
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHBInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = valInt >> 56;
      buf[1] = valInt >> 48;
      buf[2] = valInt >> 40;
      buf[3] = valInt >> 32;
      buf[4] = valInt >> 24;
      buf[5] = valInt >> 16;
      buf[6] = valInt >> 8;
      buf[7] = valInt;
      if ((valInt >> 56) == 0) {
        buf[0] = buf[0];
      } else {
        buf[7] = ~(buf[7] - 1);
        buf[6] = ~buf[6];
        buf[5] = ~buf[5];
        buf[4] = ~buf[4];
        buf[3] = ~buf[3];
        buf[2] = ~buf[2];
        buf[1] = ~buf[1];
        buf[0] = (~buf[0]) | 0x80;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHLInt8 8位有符号整型（最高位0为正，1为负 小端）
   * @example -1   ->  0x81
   * @param value 输入的值为整数，只取最后1个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHLInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      if (valInt >= 0) {
        buf[0] = (valInt);
      } else
        buf[0] = ~((valInt)-1) | 0x80;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHLInt16 16位有符号整型（最高位0为正，1为负 小端）
   * @example -257   ->  0x01 81
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHLInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[1] = valInt >> 8;
      buf[0] = valInt;

      if ((valInt >> 8) == 0) {
        buf[0] = buf[0];
      } else {
        buf[0] = ~(buf[0] - 1);
        buf[1] = (~buf[1]) | 0x80;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHLInt32 32位有符号整型（最高位0为正，1为负 小端）
   * @example -16777217   ->  0x01 00 00 81
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHLInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[3] = valInt >> 24;
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      if ((valInt >> 24) == 0) {
        buf[0] = buf[0];
      } else {
        buf[0] = ~(buf[0] - 1);
        buf[1] = ~buf[1];
        buf[2] = ~buf[2];
        buf[3] = (~buf[3]) | 0x80;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHLInt64 64位有符号整型（最高位0为正，1为负 小端）
   * @example -72057594037927937   ->  0x01 00 00 00 00 00 00 81
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["SHLInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[7] = valInt >> 56;
      buf[6] = valInt >> 48;
      buf[5] = valInt >> 40;
      buf[4] = valInt >> 32;
      buf[3] = valInt >> 24;
      buf[2] = valInt >> 16;
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      if ((valInt >> 56) == 0) {
        buf[0] = buf[0];
      } else {
        buf[0] = ~(buf[0] - 1);
        buf[1] = ~buf[1];
        buf[2] = ~buf[2];
        buf[3] = ~buf[3];
        buf[4] = ~buf[4];
        buf[5] = ~buf[5];
        buf[6] = ~buf[6];
        buf[7] = (~buf[7]) | 0x80;
      }
      return 0;
    };

    return bf;
  };

  /**
   * @brief HUBInt8 8位无符号整型（大端）
   * @example 128   ->  0x38 30
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HUBInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[1] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HUBInt16 16位无符号整型（大端）
   * @example 32896   ->  0x38 30 38 30
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HUBInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = ((uint8_t)((valInt >> 8) >> 4)) | 0x30;
      buf[1] = (((uint8_t)((valInt >> 8) << 4)) / 16) | 0x30;
      buf[2] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[3] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HUBInt32 32位无符号整型（大端）
   * @example 2155905152   ->  0x38 30 38 30 38 30 38 30
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HUBInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = ((uint8_t)((valInt >> 24) >> 4)) | 0x30;
      buf[1] = (((uint8_t)((valInt >> 24) << 4)) / 16) | 0x30;
      buf[2] = ((uint8_t)((valInt >> 16) >> 4)) | 0x30;
      buf[3] = (((uint8_t)((valInt >> 16) << 4)) / 16) | 0x30;
      buf[4] = ((uint8_t)((valInt >> 8) >> 4)) | 0x30;
      buf[5] = (((uint8_t)((valInt >> 8) << 4)) / 16) | 0x30;
      buf[6] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[7] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HUBInt64 64位无符号整型（大端）
   * @example 1157442765409226768   ->  0x31 30 31 30 31 30 31 30 31 30 31 30 31 30 31 30
   * @param value 输入的值为整数，只取最后16个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HUBInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[0] = ((uint8_t)((valInt >> 56) >> 4)) | 0x30;
      buf[1] = (((uint8_t)((valInt >> 56) << 4)) / 16) | 0x30;
      buf[2] = ((uint8_t)((valInt >> 48) >> 4)) | 0x30;
      buf[3] = (((uint8_t)((valInt >> 48) << 4)) / 16) | 0x30;
      buf[4] = ((uint8_t)((valInt >> 40) >> 4)) | 0x30;
      buf[5] = (((uint8_t)((valInt >> 40) << 4)) / 16) | 0x30;
      buf[6] = ((uint8_t)((valInt >> 32) >> 4)) | 0x30;
      buf[7] = (((uint8_t)((valInt >> 32) << 4)) / 16) | 0x30;
      buf[8] = ((uint8_t)((valInt >> 24) >> 4)) | 0x30;
      buf[9] = (((uint8_t)((valInt >> 24) << 4)) / 16) | 0x30;
      buf[10] = ((uint8_t)((valInt >> 16) >> 4)) | 0x30;
      buf[11] = (((uint8_t)((valInt >> 16) << 4)) / 16) | 0x30;
      buf[12] = ((uint8_t)((valInt >> 8) >> 4)) | 0x30;
      buf[13] = (((uint8_t)((valInt >> 8) << 4)) / 16) | 0x30;
      buf[14] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[15] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };

  /**
   * @brief HULInt8 8位无符号整型（小端）
   * @example 128   ->  0x30 38
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HULInt8"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[1] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[0] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HULInt16 16位无符号整型（小端）
   * @example 32896   ->  0x30 38 30 38
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HULInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[3] = ((uint8_t)((valInt >> 8) >> 4)) | 0x30;
      buf[2] = (((uint8_t)((valInt >> 8) << 4)) / 16) | 0x30;
      buf[1] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[0] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HULInt32 32位无符号整型（小端）
   * @example 2155905152   ->  0x30 38 30 38 30 38 30 38
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HULInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[7] = ((uint8_t)((valInt >> 24) >> 4)) | 0x30;
      buf[6] = (((uint8_t)((valInt >> 24) << 4)) / 16) | 0x30;
      buf[5] = ((uint8_t)((valInt >> 16) >> 4)) | 0x30;
      buf[4] = (((uint8_t)((valInt >> 16) << 4)) / 16) | 0x30;
      buf[3] = ((uint8_t)((valInt >> 8) >> 4)) | 0x30;
      buf[2] = (((uint8_t)((valInt >> 8) << 4)) / 16) | 0x30;
      buf[1] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[0] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HULInt64 64位无符号整型（小端）
   * @example 1157442765409226768   ->  0x30 31 30 31 30 31 30 31 30 31 30 31 30 31 30 31
   * @param value 输入的值为整数，只取最后16个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HULInt64"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[15] = ((uint8_t)((valInt >> 56) >> 4)) | 0x30;
      buf[14] = (((uint8_t)((valInt >> 56) << 4)) / 16) | 0x30;
      buf[13] = ((uint8_t)((valInt >> 48) >> 4)) | 0x30;
      buf[12] = (((uint8_t)((valInt >> 48) << 4)) / 16) | 0x30;
      buf[11] = ((uint8_t)((valInt >> 40) >> 4)) | 0x30;
      buf[10] = (((uint8_t)((valInt >> 40) << 4)) / 16) | 0x30;
      buf[9] = ((uint8_t)((valInt >> 32) >> 4)) | 0x30;
      buf[8] = (((uint8_t)((valInt >> 32) << 4)) / 16) | 0x30;
      buf[7] = ((uint8_t)((valInt >> 24) >> 4)) | 0x30;
      buf[6] = (((uint8_t)((valInt >> 24) << 4)) / 16) | 0x30;
      buf[5] = ((uint8_t)((valInt >> 16) >> 4)) | 0x30;
      buf[4] = (((uint8_t)((valInt >> 16) << 4)) / 16) | 0x30;
      buf[3] = ((uint8_t)((valInt >> 8) >> 4)) | 0x30;
      buf[2] = (((uint8_t)((valInt >> 8) << 4)) / 16) | 0x30;
      buf[1] = ((uint8_t)(valInt >> 4)) | 0x30;
      buf[0] = (((uint8_t)(valInt << 4)) / 16) | 0x30;
      return 0;
    };

    return bf;
  };
  /**
   * @brief Low16H 无符号交换高低位
   * @example 513   ->  0x01 02
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["Low16H"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief L2 无符号：4字节，高低两字节进行交换
   * @example 50594050   ->  0x01 02 03 04
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["L2"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[2] = valInt >> 24;
      buf[3] = valInt >> 16;
      buf[0] = valInt >> 8;
      buf[1] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief L2SInt16 有符号：高低交换字节
   * @example -32511   ->  0x01 81
   * @param value 输入的值为整数，只取最后2个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["L2SInt16"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[1] = valInt >> 8;
      buf[0] = valInt;
      return 0;
    };

    return bf;
  };
  /**
   * @brief L2SInt32 有符号：4字节，高低两字节进行交换
   * @example -16   ->  0xff f0 ff ff
   * @param value 输入的值为整数，只取最后4个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["L2SInt32"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      buf[2] = valInt >> 24;
      buf[3] = valInt >> 16;
      buf[0] = valInt >> 8;
      buf[1] = valInt;
      return 0;
    };

    return bf;
  };
  // /**
  //  * @brief ULInt32 32位无符号整型（小端）
  //  * @example 16909060   ->  0x04 03 02 01
  //  * @param value 输入的值为整数，只取最后4个字节
  //  * @param params 不需要
  //  * @param buf 生成的8位二进制数据
  //  */
  // EncodeFuncMap["L2Float"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
  //   auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
  //     auto valInt = ToInt(value);
  //     buf[2] = valInt >> 24;
  //     buf[3] = valInt >> 16;
  //     buf[0] = valInt >> 8;
  //     buf[1] = valInt;
  //     return 0;
  //   };

  //   return bf;
  // };
  /**
   * @brief HEXSTRUBInt  无符号大端格式：将int串转换成int字符串
   * @example 0xFEDCBA98   -> 0x46 45 44 43 42 41 39 38
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HEXSTRUBInt"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      switch (param.count) {
        case 1:
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 2:
          buf[0] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[1] = Asciival((valInt >> 8) & 0x0F);
          buf[2] = Asciival((valInt >> 4) & 0x0F);
          buf[3] = Asciival((valInt)&0x0F);
          break;
        case 4:
          buf[0] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[1] = Asciival((valInt >> 24) & 0x0F);
          buf[2] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 16) & 0x0F);
          buf[4] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 8) & 0x0F);
          buf[6] = Asciival((valInt >> 4) & 0x0F);
          buf[7] = Asciival((valInt)&0x0F);
          break;

        case 8:
          buf[0] = Asciival(((valInt >> 56) >> 4) & 0x0F);
          buf[1] = Asciival((valInt >> 56) & 0x0F);
          buf[2] = Asciival(((valInt >> 48) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 48) & 0x0F);
          buf[4] = Asciival(((valInt >> 40) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 40) & 0x0F);
          buf[6] = Asciival(((valInt >> 32) >> 4) & 0x0F);
          buf[7] = Asciival((valInt >> 32) & 0x0F);
          buf[8] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[9] = Asciival((valInt >> 24) & 0x0F);
          buf[10] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[11] = Asciival((valInt >> 16) & 0x0F);
          buf[12] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[13] = Asciival((valInt >> 8) & 0x0F);
          buf[14] = Asciival((valInt >> 4) & 0x0F);
          buf[15] = Asciival((valInt)&0x0F);
          break;

        default:
          break;
      }

      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRULInt  无符号小端格式：将int串转换成int字符串
   * @example 0xFEDCBA98   -> 0x38 39 41 42 43 44 45 46
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HEXSTRULInt"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      switch (param.count) {
        case 1:
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 2:
          buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 8) & 0x0F);
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 4:
          buf[6] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[7] = Asciival((valInt >> 24) & 0x0F);
          buf[4] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 16) & 0x0F);
          buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 8) & 0x0F);
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;

        case 8:
          buf[14] = Asciival(((valInt >> 56) >> 4) & 0x0F);
          buf[15] = Asciival((valInt >> 56) & 0x0F);
          buf[12] = Asciival(((valInt >> 48) >> 4) & 0x0F);
          buf[13] = Asciival((valInt >> 48) & 0x0F);
          buf[10] = Asciival(((valInt >> 40) >> 4) & 0x0F);
          buf[11] = Asciival((valInt >> 40) & 0x0F);
          buf[8] = Asciival(((valInt >> 32) >> 4) & 0x0F);
          buf[9] = Asciival((valInt >> 32) & 0x0F);
          buf[6] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[7] = Asciival((valInt >> 24) & 0x0F);
          buf[4] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 16) & 0x0F);
          buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 8) & 0x0F);
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;

        default:
          break;
      }

      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRSBInt  有符号大端格式：将int串转换成int字符串
   * @example -0x7777DFF0   -> 0x38 38 38 38 32 30 31 30
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HEXSTRSBInt"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      switch (param.count) {
        case 1:
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 2:
          buf[0] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[1] = Asciival((valInt >> 8) & 0x0F);
          buf[2] = Asciival((valInt >> 4) & 0x0F);
          buf[3] = Asciival((valInt)&0x0F);
          break;
        case 4:
          buf[0] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[1] = Asciival((valInt >> 24) & 0x0F);
          buf[2] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 16) & 0x0F);
          buf[4] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 8) & 0x0F);
          buf[6] = Asciival((valInt >> 4) & 0x0F);
          buf[7] = Asciival((valInt)&0x0F);
          break;

        case 8:
          buf[0] = Asciival(((valInt >> 56) >> 4) & 0x0F);
          buf[1] = Asciival((valInt >> 56) & 0x0F);
          buf[2] = Asciival(((valInt >> 48) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 48) & 0x0F);
          buf[4] = Asciival(((valInt >> 40) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 40) & 0x0F);
          buf[6] = Asciival(((valInt >> 32) >> 4) & 0x0F);
          buf[7] = Asciival((valInt >> 32) & 0x0F);
          buf[8] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[9] = Asciival((valInt >> 24) & 0x0F);
          buf[10] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[11] = Asciival((valInt >> 16) & 0x0F);
          buf[12] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[13] = Asciival((valInt >> 8) & 0x0F);
          buf[14] = Asciival((valInt >> 4) & 0x0F);
          buf[15] = Asciival((valInt)&0x0F);
          break;

        default:
          break;
      }

      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRSLInt  有符号小端格式：将int串转换成int字符串
   * @example -0x7777DFF0   -> 0x31 30 32 30 38 38 38 38
   * @param value 输入的值为整数，只取最后8个字节
   * @param params 不需要
   * @param buf 生成的8位二进制数据
   */
  EncodeFuncMap["HEXSTRSLInt"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    auto bf = [](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      auto valInt = ToInt(value);
      switch (param.count) {
        case 1:
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 2:
          buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 8) & 0x0F);
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 4:
          buf[6] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[7] = Asciival((valInt >> 24) & 0x0F);
          buf[4] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 16) & 0x0F);
          buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 8) & 0x0F);
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;
        case 8:
          buf[14] = Asciival(((valInt >> 56) >> 4) & 0x0F);
          buf[15] = Asciival((valInt >> 56) & 0x0F);
          buf[12] = Asciival(((valInt >> 48) >> 4) & 0x0F);
          buf[13] = Asciival((valInt >> 48) & 0x0F);
          buf[10] = Asciival(((valInt >> 40) >> 4) & 0x0F);
          buf[11] = Asciival((valInt >> 40) & 0x0F);
          buf[8] = Asciival(((valInt >> 32) >> 4) & 0x0F);
          buf[9] = Asciival((valInt >> 32) & 0x0F);
          buf[6] = Asciival(((valInt >> 24) >> 4) & 0x0F);
          buf[7] = Asciival((valInt >> 24) & 0x0F);
          buf[4] = Asciival(((valInt >> 16) >> 4) & 0x0F);
          buf[5] = Asciival((valInt >> 16) & 0x0F);
          buf[2] = Asciival(((valInt >> 8) >> 4) & 0x0F);
          buf[3] = Asciival((valInt >> 8) & 0x0F);
          buf[0] = Asciival((valInt >> 4) & 0x0F);
          buf[1] = Asciival((valInt)&0x0F);
          break;

        default:
          break;
      }

      return 0;
    };

    return bf;
  };
  EncodeFuncMap["String"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    int ByteLen = -1;

    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "String")) {
        continue;
      }
      if (ByteLen <= 0) {
        absl::SimpleAtoi(arg, &ByteLen);
      }
    }
    if (ByteLen < 0) {
      ByteLen = 0;
    }
    auto bf = [ByteLen](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (ByteLen <= 0) return -1;
      auto valInt = ToInt(value);
      uint8_t tempVal[8];
      tempVal[0] = valInt >> 56;
      tempVal[1] = valInt >> 48;
      tempVal[2] = valInt >> 40;
      tempVal[3] = valInt >> 32;
      tempVal[4] = valInt >> 24;
      tempVal[5] = valInt >> 16;
      tempVal[6] = valInt >> 8;
      tempVal[7] = valInt;
      int index = 0;
      int count = ByteLen / 2;
      for (int i = 0; i < count; i++) {
        buf[index++] = (tempVal[(8 - count + i)] >> 4) > 9 ? (tempVal[(8 - count + i)] >> 4) + 0x37 : (tempVal[(8 - count + i)] >> 4) + 0x30;

        buf[index++] = (tempVal[(8 - count + i)] & 0x0F) > 9 ? (tempVal[(8 - count + i)] & 0x0F) + 0x37 : (tempVal[(8 - count + i)] & 0x0F) + 0x30;
      }

      return 0;
    };
    return bf;
  };

  EncodeFuncMap["CodeConvert"] = [](const std::vector<std::string_view> &args) -> EncodeFunc {
    std::string in_encode;
    std::string out_encode;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "String")) {
        continue;
      }
      if (in_encode.empty()) {
        in_encode = arg;
        continue;
      } else {
        out_encode = arg;
        break;
      }
    }
    if (in_encode.empty()) in_encode = "utf-8";

    if (out_encode.empty()) out_encode = "gb2312";

    auto bf = [in_encode, out_encode](const IntDoubleString &value, const CodecParam &param, uint8_t *buf) -> int {
      if (value.index() != 2) return -1;
      auto conv = std::make_shared<iconvpp::converter>(in_encode, out_encode);
      std::string res;
      conv->convert(std::get<2>(value), res);
      int i = 0;
      for (const auto &c : res) {
        buf[i++] = c;
      }
      return 0;
    };
    return bf;
  };
  /*---------------------------------------------------------------------------------------------------*/
  /*------------------------------------------Decode-- ------------------------------------------------*/
  /**
   * @brief UBInt8 8位无符号整型（大端）
   * @example 0x01 -> 1
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为一个字节的整数
   */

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

  /**
   * @brief UBInt16 16位无符号整型（大端）
   * @example 1,1 ->  0x101   2,2 ->0x202
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为两个字节大小的整数
   */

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
  /**
   * @brief UBInt24 24位无符号整型（大端）
   * @example 1,1，1 ->  0x10101   2，2,2 ->0x20202
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为三个字节大小的整数
   */

  DecodeFuncMap["UBInt24"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[0] << 16 | (int64_t)valBuffer[1] << 8 | (int64_t)valBuffer[2];
      return 0;
    };

    return bf;
  };
  /**
   * @brief UBInt32 32位无符号整型（大端）
   * @example 1,1，1，1 ->  0x1010101   2，2,2，2 ->0x2020202
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为四个字节大小的整数
   */

  DecodeFuncMap["UBInt32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[0] << 24 | (int64_t)valBuffer[1] << 16 | (int64_t)valBuffer[2] << 8 | (int64_t)valBuffer[3];
      return 0;
    };

    return bf;
  };
  /**
   * @brief UBInt64 64位无符号整型（大端）
   * @example 1,1,1，1，1,1,1，1-> 0x101010101010101
   * 2,2,2，2，2,2,2，2->0x20202020202
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为八个字节大小的整数
   */
  DecodeFuncMap["UBInt64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[0] << 56 | (int64_t)valBuffer[1] << 48 | (int64_t)valBuffer[2] << 40 | (int64_t)valBuffer[3] << 32 |
              (int64_t)valBuffer[4] << 24 | (int64_t)valBuffer[5] << 16 | (int64_t)valBuffer[6] << 8 | (int64_t)valBuffer[7];
      return 0;
    };

    return bf;
  };

  /**
   * @brief ULInt8 8位无符号整型（小端）
   * @example  0x01 -> 1
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为一个字节大小的整数
   */
  DecodeFuncMap["ULInt8"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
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
  /**
   * @brief ULInt16 16位无符号整型（小端）
   * @example 0x02 01 -> 258
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为两个字节大小的整数
   */

  DecodeFuncMap["ULInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[1] << 8 | (int64_t)valBuffer[0];
      return 0;
    };

    return bf;
  };
  /**
   * @brief ULInt24 24位无符号整型（小端）
   * @example 0x03 02 01 -> 66051
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为3个字节大小的整数
   */

  DecodeFuncMap["ULInt24"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[2] << 16 | (int64_t)valBuffer[1] << 8 | (int64_t)valBuffer[0];
      return 0;
    };

    return bf;
  };
  /**
   * @brief ULInt32 32位无符号整型（小端）
   * @example 0x04 03 02 01 -> 16909060
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为4个字节大小的整数
   */
  DecodeFuncMap["ULInt32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[3] << 24 | (int64_t)valBuffer[2] << 16 | (int64_t)valBuffer[1] << 8 | (int64_t)valBuffer[0];
      return 0;
    };

    return bf;
  };
  /**
   * @brief ULInt64 64位无符号整型（小端）
   * @example 0x08 07 06 05 04 03 02 01 -> 72623859790382856
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["ULInt64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)valBuffer[7] << 56 | (int64_t)valBuffer[6] << 48 | (int64_t)valBuffer[5] << 40 | (int64_t)valBuffer[4] << 32 |
              (int64_t)valBuffer[3] << 24 | (int64_t)valBuffer[2] << 16 | (int64_t)valBuffer[1] << 8 | (int64_t)valBuffer[0];
      return 0;
    };

    return bf;
  };

  /**
   * @brief BitField
   * 取二进制的其中的位：若取单独位，则参数用"offset"表示；若取连续多个位，则参数用"start-end"表示。
   * @example BitField(0): 0x17 -> 1 ;BitField(0-2): 0x17 -> 7
   * @param buf  输入为8位二进制数据
   * @param params 参数格式1：(pos)；格式2：(start,end)
   * @param value 生成的值为int64整数
   */
  DecodeFuncMap["Bit"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int bitoffset = -1;

    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "Bit")) {
        continue;
      }
      if (bitoffset < 0) {
        absl::SimpleAtoi(arg, &bitoffset);
      }
    }
    if (bitoffset < 0) {
      bitoffset = 0;
    }
    auto bf = [bitoffset](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal = 0;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.count % 2 == 0) {
        for (int i = 0; i < param.count; i++) {
          tmpVal = (tmpVal << 8) | (uint64_t)valBuffer[i];
        }
        if (param.bitcount > 0) {
          value = (int64_t)(tmpVal >> param.bitoffset) & 1;
        } else {
          value = (int64_t)tmpVal & 1;
        }
        return 0;
      }
      if (param.bitoffset > 0) {
        value = (((int64_t)valBuffer[param.count - 1]) >> param.bitoffset) & 1;
        return 0;
      }
      value = value = (((int64_t)valBuffer[param.count - 1]) >> bitoffset) & 1;
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["BitField"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int firstBit = -1;
    int secondBit = -1;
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
      if (firstBit >= 64 || secondBit >= 64) return -1;
      uint64_t tmpVal = 0;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      } else {
        for (int i = 0; i < param.count; i++) {
          tmpVal = tmpVal | (((uint64_t)valBuffer[i]) << ((param.count - i - 1) * 8));
        }
      }
      tmpVal = tmpVal >> firstBit;
      tmpVal = tmpVal << (63 - secondBit + firstBit);
      tmpVal = tmpVal >> (63 - secondBit + firstBit);
      value = (int64_t)tmpVal;
      return 0;
    };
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

  ///////////////////////////////////////////////////////////////////////////////////////////

  /**
   * @brief SBInt8 8位有符号整型（大端）
   * @example 0x88 -> -120
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为1个字节大小的整数
   */
  DecodeFuncMap["SBInt8"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int8_t res = (int8_t)valBuffer[0];
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief SBInt16 16位有符号整型（大端）
   * @example 0x88 01 -> -32767
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为2个字节大小的整数
   */
  DecodeFuncMap["SBInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int16_t res = (int16_t)valBuffer[0] << 8 | (int16_t)valBuffer[1];
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt24 24位有符号整型（大端）
   * @example 0x80 01 01 -> -8388351
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为3个字节大小的整数
   */
  DecodeFuncMap["SBInt24"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      res = (int64_t)((int)valBuffer[0] << 16 | (int)valBuffer[1] << 8 | (int)valBuffer[2]);
      if ((valBuffer[0] & 0x80) == 0x80) {
        value = (int64_t)((res ^ 0xFFFFFF) + 1) * -1;
        return 0;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt32 32位有符号整型（大端）
   * @example 0x80 00 00 01 -> -2147483647
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为4个字节大小的整数
   */
  DecodeFuncMap["SBInt32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int32_t res = (int32_t)valBuffer[0] << 24 | (int32_t)valBuffer[1] << 16 | (int32_t)valBuffer[2] << 8 | (int32_t)valBuffer[3];
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SBInt64 64位有符号整型（大端）
   * @example 0x88 00 00 00 00 00 00 01-> -9223372036854775807
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["SBInt64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = (int64_t)valBuffer[0] << 56 | (int64_t)valBuffer[1] << 48 | (int64_t)valBuffer[2] << 40 | (int64_t)valBuffer[3] << 32 |
                    (int64_t)valBuffer[4] << 24 | (int64_t)valBuffer[5] << 16 | (int64_t)valBuffer[6] << 8 | (int64_t)valBuffer[7];
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief SHBInt16 16位整型（大端），第一个字节第8个bit为1表示负数
   * @example 0xFF 01 -> -32513
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为2个字节大小的整数
   */
  DecodeFuncMap["SHBInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int16_t res = ((int64_t)valBuffer[0] << 8 | (int64_t)valBuffer[1]);
      if ((valBuffer[0] & 0x80) == 0x80) {
        res = (res & 0x7FFF) * (-1);
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SHLInt16 16位有符号整型（小端），第二个字节第8个bit为1表示负数
   * @example 0x01 FF  -> -32513
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为2个字节大小的整数
   */
  DecodeFuncMap["SHLInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int16_t res = 0;
      res = (int16_t)valBuffer[1] << 8 | (int16_t)valBuffer[0];
      if ((valBuffer[1] & 0x80) == 0x80) {
        res = (res & 0x7FFF) * (-1);
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt8 8位有符号整型（小端）
   * @example 0x88 -> -120
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为1个字节大小的整数
   */
  DecodeFuncMap["SLInt8"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      uint8_t res;
      if ((valBuffer[0] & 0x80) == 0x80) {
        res = (~valBuffer[0] + 0x01);
        value = (int64_t)res * (-1);
      } else {
        value = (int64_t)valBuffer[0];
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief SLInt16 16位有符号整型（小端）
   * @example 0x01 88 -> -30719
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为2个字节大小的整数
   */
  DecodeFuncMap["SLInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int16_t res = 0;
      res = (int64_t)((int)valBuffer[1] << 8 | (int)valBuffer[0]);
      if ((valBuffer[1] & 0x80) == 0x80) {
        value = (int64_t)(uint16_t(~res + 1)) * -1;
        return 0;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief SLInt24 24位有符号整型（小端）
   * @example 0x01 01 80 -> -8388351
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为3个字节大小的整数
   */
  DecodeFuncMap["SLInt24"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      res = (int64_t)((int)valBuffer[2] << 16 | (int)valBuffer[1] << 8 | (int)valBuffer[0]);
      if ((valBuffer[2] & 0x80) == 0x80) {
        value = (int64_t)((res ^ 0xFFFFFF) + 1) * -1;
        return 0;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief SLInt32 32位有符号整型（小端）
   * @example 0x01 00 00 80 -> -2147483647
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为4个字节大小的整数
   */
  DecodeFuncMap["SLInt32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      res = (int64_t)((int)valBuffer[3] << 24 | (int)valBuffer[2] << 16 | (int)valBuffer[1] << 8 | (int)valBuffer[0]);
      if ((valBuffer[3] & 0x80) == 0x80) {
        value = (int64_t)(uint32_t(~res + 1)) * -1;
        return 0;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief SLInt64 64位有符号整型（小端）
   * @example 0x01 00 00 00 00 00 00 80 ->  -9223372036854775807
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["SLInt64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      res = (int64_t)((int64_t)valBuffer[7] << 56 | (int64_t)valBuffer[6] << 48 | (int64_t)valBuffer[5] << 40 | (int64_t)valBuffer[4] << 32 |
                      (int)valBuffer[3] << 24 | (int)valBuffer[2] << 16 | (int)valBuffer[1] << 8 | (int)valBuffer[0]);
      if ((valBuffer[7] & 0x80) == 0x80) {
        value = (int64_t)(uint64_t(~res + 1)) * -1;
        return 0;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };
  // /**
  //  * @brief HB 将所有的byte数据转化成对应的字符串
  //  * @example 0x12 34 56 78 -> 0x123456
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成长度为原来一半的整数
  //  */
  DecodeFuncMap["HB"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int startPos = -1;
    int size = -1;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "HB")) {
        continue;
      }
      if (startPos < 0) {
        absl::SimpleAtoi(arg, &startPos);
      } else {
        absl::SimpleAtoi(arg, &size);
      }
    }
    if (startPos < 0) {
      startPos = 0;
    }
    if (size <= 0) {
      size = 0;
    }
    auto bf = [startPos,size](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      std::string res = "";

      if(size>0){
        for (int i = startPos; i < (startPos + size); i++) {
        res += HexTOChar(valBuffer[i] >> 4);
        res += HexTOChar(valBuffer[i] & 0x0f);
      }
      }else{
        for (int i = 0; i < param.count; i++) {
        res+= HexTOChar(valBuffer[i] >> 4);
        res += HexTOChar(valBuffer[i] & 0x0f);
      }
      }


      value = res;
      return 0;
    };

    return bf;
  };
  // /**
  //  * @brief BH 将16进制字符串转化成字节
  //  * @example 0x41 42 43 44 45 46 31 32 -> 0xABCDEF12
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成长度为原来一半的整数
  //  */
  DecodeFuncMap["BH"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tmp = 0x00;
      int64_t sum = 0x00;
      int64_t mmp = 0x00;
      for (auto i = 0; i < param.count; i++) {
        if (i % 2 == 0) {
          if (valBuffer[i] >= 0x41) {
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) + 0x90);
          } else
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)));
        } else {
          if (buf[i] >= 0x41) {
            mmp = (int64_t)(((uint8_t)((int)(valBuffer[i] << 4)) / 16) + 0x09);
          } else
            mmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) / 16);
        }
        if (i % 2 != 0) {
          sum = (sum << 8) | (tmp | mmp);
        }
      }
      value = (int64_t)sum;
      return 0;
    };

    return bf;
  };
  // /**
  //  * @brief BB30 取每个字节的低四位组合成新的十六进制数
  //  * @example 0x31 30 33 39 -> 0x1039
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成长度为原来一半的整数
  //  */
  DecodeFuncMap["BB30"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tmp = 0x00;
      int64_t sum = 0x00;
      int64_t mmp = 0x00;
      for (auto i = 0; i < param.count; i++) {
        if (i % 2 == 0) {
          if (valBuffer[i] >= 0x41) {
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) + 0x90);
          } else
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)));
        } else {
          if (buf[i] >= 0x41) {
            mmp = (int64_t)(((uint8_t)((int)(valBuffer[i] << 4)) / 16) + 0x09);
          } else
            mmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) / 16);
        }
        if (i % 2 != 0) {
          sum = (sum << 8) | (tmp | mmp);
        }
      }
      value = (int64_t)sum;
      return 0;
    };

    return bf;
  };

  // /**
  //  * @brief B30B 将byte转高4位和低4位分开各加0x30
  //  * @example 0x01 02 03 04 -> 0x3031303230333034
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成二倍字节长度的整数
  //  */
  DecodeFuncMap["B30B"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      uint8_t ptm[256];
      uint64_t str = 0x00;
      for (auto i = 0, j = 0; i < param.count; i++, j = j + 2) {
        ptm[j] = ((uint8_t)(valBuffer[i] >> 4) | 0x30);
        ptm[j + 1] = (((uint8_t)(valBuffer[i] << 4) / 16) | 0x30);
      }
      for (auto i = 0; i < param.count * 2; i++) {
        str = (int64_t)((str << 8) | (uint8_t)ptm[i]);
      }
      value = (int64_t)str;
      return 0;
    };

    return bf;
  };
  // /**
  //  * @brief HEXB30 将ascii字符减30,重新组成十进制数
  //  * @example 0x39 3A 3B 3C 31 30-> 9ABC10
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成ascii字符每个字节减30后对应的字符串
  //  */
  DecodeFuncMap["HEXB30"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      std::string res;
      for (auto i = 0; i < param.count; i++) {
        if (valBuffer[i] < 0x3A) {
          res.push_back((char)valBuffer[i]);
        } else
          res.push_back((char)(valBuffer[i] + 0x07));
      }
      value = res;
      return 0;
    };

    return bf;
  };
  // /**
  //  * @brief HexDirect 将hex数组转化为字符串
  //  * @example 0x39 32 -> 3932
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为和hex数组一样的字符串
  //  */
  DecodeFuncMap["HexDirect"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      std::string val;
      auto test = [&](char a) {
        std::string o;
        if (a >= 0 && a <= 9) {
          o = char(0x30 + a);
        } else if (a >= 0xA && a <= 0xF) {
          o = ('A' + (a - 0xA));
        }
        return o;
      };

      for (auto i = 0; i < param.count; i++) {
        char l = valBuffer[i] & 0x0F;
        char h = (valBuffer[i] & 0xF0) >> 4;
        std::string o;
        o += test(h);
        o += test(l);
        val += o;
      }
      value = (std::string)val;
      return 0;
    };

    return bf;
  };

  // /**
  //  * @brief AsciiString 将ascii码转化为字符串
  //  * @example 0x41 42 43 44 45 46 31 32 -> ABCDEF12
  //  * @param buf  输入为8位二进制数据
  //  * @param params 不需要
  //  * @param value 生成的值为ascii码对应的字符串
  //  */
  DecodeFuncMap["AsciiString"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      std::string res="";
      for(int i =0; i<param.count;i++)
      {
        if(valBuffer[i]==0)
        {
          res+="00";
        }else{
          res+=valBuffer[i];
        }
      }
      value = res;
      return 0;
    };

    return bf;
  };

  /**
   //  * @brief BFloat32 32位大端浮点数
   //  * @example 0xC1 48 00 00 -> -12.5
   //  * @param buf  输入为8位二进制数据
   //  * @param params 不需要
   //  * @param value 生成的值为四个字节大小的整数
   //  */
  DecodeFuncMap["BFloat32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int tempval;
      tempval = (((int)valBuffer[0]) << 24 | ((int)valBuffer[1]) << 16 | ((int)valBuffer[2]) << 8 | ((int)valBuffer[3]));
      float res = (*(float *)&tempval);
      // float res = (float)tempval;
      value = (double)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief BFloat64 64位大端浮点数
   * @example 0xC1 48 00 00 00 00 00 00 -> -3145728
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为八个字节大小的整数
   */
  DecodeFuncMap["BFloat64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tempval;
      tempval = ((int64_t)valBuffer[0]) << 56 | ((int64_t)valBuffer[1]) << 48 | ((int64_t)valBuffer[2]) << 40 | ((int64_t)valBuffer[3]) << 32 |
                ((int64_t)valBuffer[4]) << 24 | ((int)valBuffer[5]) << 16 | ((int)valBuffer[6]) << 8 | ((int)valBuffer[7]);
      double res = (*(double *)&tempval);
      // float res = (float)tempval;
      value = res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief LFloat32 32位小端浮点数
   * @example 0x00 00 48 C1-> -12.5
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为八个字节大小的整数
   */
  DecodeFuncMap["LFloat32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int tempval;
      tempval = (((int)valBuffer[3]) << 24 | ((int)valBuffer[2]) << 16 | ((int)valBuffer[1]) << 8 | ((int)valBuffer[0]));
      float res = (*(float *)&tempval);
      // float res = (float)tempval;
      value = (double)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief LFloat64 64位小端浮点数
   * @example 0x00 00 00 00 00 00 48 C1 -> -3145728
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为八个字节大小的整数
   */
  DecodeFuncMap["LFloat64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tempval;
      tempval = ((int64_t)valBuffer[7]) << 56 | ((int64_t)valBuffer[6]) << 48 | ((int64_t)valBuffer[5]) << 40 | ((int64_t)valBuffer[4]) << 32 |
                ((int64_t)valBuffer[3]) << 24 | ((int)valBuffer[2]) << 16 | ((int)valBuffer[1]) << 8 | ((int)valBuffer[0]);
      double res = (*(double *)&tempval);
      // float res = (float)tempval;
      value = res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief Low16H 无符号交换高低字节
   * @example 0x01 02 -> 0x01 02 = 513
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为两个字节大小的整数
   */
  DecodeFuncMap["Low16H"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)((int)valBuffer[1] << 8 | (int)valBuffer[0]);
      return 0;
    };

    return bf;
  };

  /**
   * @brief HEXSTRBFloat32 32位float（大端）
   * @example 0x43 31 34 38 30 30 30 30 -> -12.5
   * @param buf  输入为16进制数据
   * @param params 不需要
   * @param value 生成的值为float型数据
   */
  DecodeFuncMap["HEXSTRBFloat32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      unsigned short but[10];
      uint16_t j = 0;
      for (auto i = 0; i < 8; i = i + 2) {
        but[j] = TwoHexCharToChar((char)valBuffer[i], (char)valBuffer[i + 1]);
        j++;
      }
      int tempval;
      tempval = (((int)but[0]) << 24 | ((int)but[1]) << 16 | ((int)but[2]) << 8 | ((int)but[3]));
      float res = (*(float *)&tempval);
      value = (double)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief HEXSTRLFloat32 32位float（小端）
   * @example 0x30 30 30 30 34 38 43 31 -> -12.5
   * @param buf  输入为16进制数据
   * @param params 不需要
   * @param value 生成的值为float型数据
   */
  DecodeFuncMap["HEXSTRLFloat32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      unsigned short but[10];
      uint16_t j = 0;
      for (auto i = 0; i < 8; i = i + 2) {
        but[j] = TwoHexCharToChar((char)valBuffer[i], (char)valBuffer[i + 1]);
        j++;
      }
      int tempval;
      tempval = (((int)but[3]) << 24 | ((int)but[2]) << 16 | ((int)but[1]) << 8 | ((int)but[0]));
      float res = (*(float *)&tempval);
      value = (double)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief HEXSTRBFloat64 32位float（大端）
   * @example 0x43 31 34 38 30 30 30 30 30 30 30 30 30 30 30 30 -> -3145728
   * @param buf  输入为16进制数据
   * @param params 不需要
   * @param value 生成的值为float型数据
   */
  DecodeFuncMap["HEXSTRBFloat64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      unsigned short but[8];
      uint16_t j = 0;
      for (auto i = 0; i < 16; i = i + 2) {
        but[j] = TwoHexCharToChar((char)valBuffer[i], (char)valBuffer[i + 1]);
        j++;
      }
      int64_t tempval;
      tempval = ((int64_t)but[0]) << 56 | ((int64_t)but[1]) << 48 | ((int64_t)but[2]) << 40 | ((int64_t)but[3]) << 32 | ((int64_t)but[4]) << 24 |
                ((int)but[5]) << 16 | ((int)but[6]) << 8 | ((int)but[7]);
      double res = (*(double *)&tempval);
      value = (double)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRLFloat64 32位float（小端）
   * @example 0x30 30 30 30 30 30 30 30 30 30 30 30 34 38 43 31 -> -3145728
   * @param buf  输入为16进制数据
   * @param params 不需要
   * @param value 生成的值为float型数据
   */
  DecodeFuncMap["HEXSTRLFloat64"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      unsigned short but[8];
      uint16_t j = 0;
      for (auto i = 0; i < 16; i = i + 2) {
        but[j] = TwoHexCharToChar((char)valBuffer[i], (char)valBuffer[i + 1]);
        j++;
      }
      int64_t tempval;
      tempval = ((int64_t)but[7]) << 56 | ((int64_t)but[6]) << 48 | ((int64_t)but[5]) << 40 | ((int64_t)but[4]) << 32 | ((int64_t)but[3]) << 24 |
                ((int)but[2]) << 16 | ((int)but[1]) << 8 | ((int)but[0]);
      double res = (*(double *)&tempval);
      value = (double)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief B30UBInt （无符号大端）
   * @example 0x41 42 43 44 45 46 31 32 -> 0xABCDEF12
   * @param buf  输入为16进制数据
   * @param params 需要传入计算数据长度
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["B30UBInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tmp = 0x00;
      int64_t sum = 0x00;
      int64_t mmp = 0x00;
      for (auto i = 0; i < param.count; i++) {
        if (i % 2 == 0) {
          if (valBuffer[i] >= 0x41) {
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) + 0x90);
          } else
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)));
        } else {
          if (valBuffer[i] >= 0x41) {
            mmp = (int64_t)(((uint8_t)((int)(valBuffer[i] << 4)) / 16) + 0x09);
          } else
            mmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) / 16);
        }
        if (i % 2 != 0) {
          sum = (sum << 8) | (tmp | mmp);
        }
      }
      value = (int64_t)sum;
      return 0;
    };

    return bf;
  };
  /**
   * @brief B30UBInt （无符号小端）
   * @example 0x41 42 43 44 45 46 31 32 -> 0x12EFCDAB
   * @param buf  输入为16进制数据
   * @param params 需要传入计算数据长度
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["B30ULInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tmp = 0x00;
      int64_t sum = 0x00;
      int64_t mmp = 0x00;
      uint8_t k = 0;
      for (auto i = 0; i < param.count; i++) {
        if (i % 2 == 0) {
          if (valBuffer[i] >= 0x41) {
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) + 0x90);
          } else
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)));
        } else {
          if (valBuffer[i] >= 0x41) {
            mmp = (int64_t)(((uint8_t)((int)(valBuffer[i] << 4)) / 16) + 0x09);
          } else
            mmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) / 16);
        }
        if (i % 2 != 0) {
          sum = sum | ((tmp | mmp) << (8 * k));
          k++;
        }
      }
      value = (int64_t)sum;
      return 0;
    };

    return bf;
  };
  /**
   * @brief B30UBInt （有符号大端）
   * @example 0x 38 30 30 30 30 30 30 31 -> -2147483647
   * @param buf  输入为16进制数据
   * @param params 需要传入计算数据长度
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["B30SBInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tmp = 0x00;
      int32_t sum = 0x00;
      int64_t mmp = 0x00;
      for (auto i = 0; i < param.count; i++) {
        if (i % 2 == 0) {
          if (valBuffer[i] >= 0x41) {
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) + 0x90);
          } else
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)));
        } else {
          if (valBuffer[i] >= 0x41) {
            mmp = (int64_t)(((uint8_t)((int)(valBuffer[i] << 4)) / 16) + 0x09);
          } else
            mmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) / 16);
        }
        if (i % 2 != 0) {
          sum = (int32_t)(sum << 8) | (tmp | mmp);
        }
      }
      value = (int64_t)sum;
      return 0;
    };

    return bf;
  };
  /**
   * @brief B30SLInt （有符号小端）
   * @example 0x30 31 30 30 30 30 38 30 -> -2147483647
   * @param buf  输入为16进制数据
   * @param params 需要传入计算数据长度
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["B30SLInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t tmp = 0x00;
      int32_t sum = 0x00;
      int64_t mmp = 0x00;
      uint8_t k = 0;
      for (auto i = 0; i < param.count; i++) {
        if (i % 2 == 0) {
          if (valBuffer[i] >= 0x41) {
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) + 0x90);
          } else
            tmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)));
        } else {
          if (valBuffer[i] >= 0x41) {
            mmp = (int64_t)(((uint8_t)((int)(valBuffer[i] << 4)) / 16) + 0x09);
          } else
            mmp = (int64_t)((uint8_t)((int)(valBuffer[i] << 4)) / 16);
        }
        if (i % 2 != 0) {
          sum = (int32_t)(sum | ((tmp | mmp) << (8 * k)));
          k++;
        }
      }
      value = (int64_t)sum;
      return 0;
    };

    return bf;
  };
  /**
   * @brief B30UBInt8 （无符号大端）
   * @example 0x41 32 -> 0xA2
   * @param buf  输入为16进制数据
   * @param params 需要传入计算数据长度
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["B30UBInt8"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t sum = 0x00;
      int64_t ptm = 0x00;
      int64_t mmp = 0x00;
      if (valBuffer[0] >= 0x41) {
        sum = (int64_t)((uint8_t)(valBuffer[0] << 4) + 0x90);
      } else
        sum = (int64_t)((uint8_t)(valBuffer[0] << 4));
      if (valBuffer[1] >= 0x41) {
        ptm = (int64_t)((((uint8_t)(valBuffer[1] << 4)) / 16) + 0x09);
      } else
        ptm = (int64_t)(((uint8_t)(valBuffer[1] << 4)) / 16);
      mmp = (sum | ptm);
      value = (int64_t)mmp;
      return 0;
    };

    return bf;
  };
  /**
   * @brief HexString 截取数据前m个字节转化为ASCII字符串
   * @example 0x31 32 33 34-> "3132330"
   * @param buf  输入为16进制数据
   * @param params 截取数据长度及偏移量
   * @param value 生成的值为string型数据
   */
  DecodeFuncMap["HexString"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int firstarg = -1;
    int secondarg = -1;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "HexString")) {
        continue;
      }
      if (firstarg < 0) {
        absl::SimpleAtoi(arg, &firstarg);
      } else {
        absl::SimpleAtoi(arg, &secondarg);
      }
    }
    if (firstarg < 0) {
      firstarg = 0;
      secondarg = 0;
    }
    if (secondarg <= 0) {
      secondarg = firstarg;
    }
    auto bf = [firstarg, secondarg](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      uint8_t prt[256];
      uint8_t mmp[256];
      uint8_t str[256];
      uint8_t tmp[256];
      int num = 0;

      for (auto i = 0; i < (firstarg); i++) {
        mmp[i] = valBuffer[i] >> 4;
      }
      for (auto i = 0; i < (firstarg); i++) {
        prt[i] = ((uint8_t)(valBuffer[i] << 4)) / 16;
      }
      for (auto i = 0, j = 0; i < (firstarg); i++) {
        str[i] = (uint8_t)HexTOChar(mmp[i]);
        tmp[i] = (uint8_t)HexTOChar(prt[i]);
      }
      char fss[1024];
      for (auto i = 0, j = 0; i < (2 * firstarg); i++, j = j + 2) {
        fss[j] = (char)str[i];
        fss[j + 1] = (char)tmp[i];
      }
      for (auto i = 0; i >= 0; i++) {
        if (((int)valBuffer[i]) == 0) {
          break;
        }
        num++;
      }
      if (secondarg <= num) {
        fss[firstarg * 2] = '\0';
      } else {
        for (auto i = 0; i <= secondarg - num; i++) {
          fss[firstarg * 2 + i] = '0';
        }
        fss[firstarg * 2 + (secondarg - num)] = '\0';
      }
      value = (std::string)(fss);
      return 0;
    };

    return bf;
  };
  /**
   * @brief HexStrBitStruct 16进制字符串，取其中的Bit
   * @example 0x31 41 01 00 01 00 01 00-> 0x1A
   * @param buf  输入为16进制字符串数据
   * @param params 数据长度及偏移量
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["HexStrBitStruct"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int firstarg = -1;
    int secondarg = -1;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "HexStrBitStruct")) {
        continue;
      }
      if (firstarg < 0) {
        absl::SimpleAtoi(arg, &firstarg);
      } else {
        absl::SimpleAtoi(arg, &secondarg);
      }
    }
    if (firstarg < 0) {
      firstarg = 0;
      secondarg = 0;
    }
    if (secondarg <= 0) {
      secondarg = firstarg;
    }
    auto bf = [secondarg, firstarg](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);

      std::string src;
      for (int i = 0; i < param.count; i++) {
        src.push_back(valBuffer[i]);
      }

      uint32_t val = 0;
      sscanf(src.c_str(), "%x", &val);
      if (firstarg != secondarg) {
        try {
          int start = firstarg, end = secondarg;
          val = val >> start;
          val = val << (32 - end - 1 + start);
          val = val >> (32 - end - 1 + start);
          value = (int64_t)val;
        } catch (const std::exception &e) {
          std::cerr << e.what() << '\n';
          return -1;
        }
      } else {
        try {
          if (param.bitcount > 0) {
            value = (int64_t)(val >> param.bitoffset) & 0x01;
          } else {
            value = (int64_t)(val >> firstarg) & 0x01;
          }
        } catch (const std::exception &e) {
          std::cerr << e.what() << '\n';
          return -1;
        }
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief FloatStr 将字符串浮点数转化为Float
   * @example 0x ‘-’ 31 32 33 34-> 0x1A
   * @param buf  输入为字符串浮点数数据
   * @param params 数据长度
   * @param value 生成的值为float型数据
   */
  DecodeFuncMap["FloatStr"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      std::string src;
      for (int i = 0; i < param.count; i++) {
        src.push_back(valBuffer[i]);
      }
      if (src == "") return -1;
      value = std::atof(src.c_str());
      return 0;
    };

    return bf;
  };
  /**
   * @brief FloatStr 将字符串int转化为Hex字符串
   * @example
   * @param buf  输入为字符串int数据
   * @param params 数据长度
   * @param value 生成的值为Hex型数据
   */
  DecodeFuncMap["IntStr"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      std::string src;
      for (int i = 0; i < param.count; i++) {
        src.push_back(valBuffer[i]);
      }
      try {
        value = (int64_t)std::stoi(src.c_str());
      } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return -1;
      }
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["LecsLen"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      uint8_t check = 0;
      uint16_t sum = 0;
      uint16_t b_byte = 0;
      uint16_t l_byte = 0;
      b_byte = valBuffer[0];
      l_byte = valBuffer[1];
      sum = b_byte >> 4;
      check = (b_byte & 0x0F) + (l_byte >> 4) + (l_byte & 0x0F);
      check = (~(check % 16) + 1) & 0x0F;
      if (check != sum) return -1;
      value = (int64_t)((b_byte & 0x0F) * 256 + l_byte);
      return 0;
    };

    return bf;
  };

  DecodeFuncMap["LecsLenHex"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      uint8_t check = 0;
      uint16_t sum = 0;
      uint16_t b_byte = 0;
      uint16_t l_byte = 0;
      b_byte = TwoHexCharToChar(valBuffer[0], valBuffer[1]);
      l_byte = TwoHexCharToChar(valBuffer[2], valBuffer[3]);
      sum = b_byte >> 4;
      check = (b_byte & 0x0F) + (l_byte >> 4) + (l_byte & 0x0F);
      check = (~(check % 16) + 1) & 0x0F;
      if (check != sum) return -1;
      value = (int64_t)((b_byte & 0x0F) * 256 + l_byte);
      return 0;
    };

    return bf;
  };
  /**
   * @brief IsEqual 判断是否相等
   * @example 0x01 01 ->1
   * @param buf  输入为16进制数据
   * @param params 数据长度及相比较数据和大小端
   * @param value 生成的值为int型数据
   */
  DecodeFuncMap["IsEqual"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int firstarg = -1;
    int secondarg = -1;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "IsEqual")) {
        continue;
      }
      if (firstarg < 0) {
        absl::SimpleAtoi(arg, &firstarg);
      } else {
        absl::SimpleAtoi(arg, &secondarg);
      }
    }
    auto bf = [firstarg, secondarg](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int input = 0;
      try {
        input = firstarg;
      } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return -1;
      }

      int tempVal_ = 0;
      if (secondarg == 'B') {
        for (int i = 0; i < param.count; i++) {
          tempVal_ |= ((uint64_t)valBuffer[param.count - i - 1]) << (i * 8);
        }
      } else {
        for (int i = 0; i < param.count; i++) {
          tempVal_ |= ((uint64_t)valBuffer[i]) << (i * 8);
        }
      }
      if (tempVal_ == input) {
        value = (int64_t)1;
      } else {
        value = (int64_t)0;
      }
      return 0;
    };

    return bf;
  };
  /**
   * @brief HEXSTRUBInt  无符号大端格式：将int字符串转换成int串
   * @example 0x38 38 38 38 32 30 31 30   -> 0x88882010
   * @param value 输入8位二进制数据
   * @param params 不需要
   * @param buf 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["HEXSTRUBInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      uint8_t buf_temp[8];
      switch (param.count) {
        case 2:
          for (auto i = 0; i < 1; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = buf_temp[0];
          break;
        case 4:
          for (auto i = 0; i < 2; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int64_t)((int)buf_temp[0] << 8 | (int)buf_temp[1]);
          break;
        case 8:
          for (auto i = 0; i < 4; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int64_t)((int64_t)buf_temp[0] << 24 | (int)buf_temp[1] << 16 | (int)buf_temp[2] << 8 | (int)buf_temp[3]);
          break;
        case 16:
          for (auto i = 0; i < 8; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int64_t)((int64_t)buf_temp[0] << 56 | (int64_t)buf_temp[1] << 48 | (int64_t)buf_temp[2] << 40 | (int64_t)buf_temp[3] << 32 |
                          (int64_t)buf_temp[4] << 24 | (int)buf_temp[5] << 16 | (int)buf_temp[6] << 8 | (int)buf_temp[7]);
          break;

        default:
          break;
      }
      value = res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief HEXSTRULInt  无符号小端格式：将int字符串转换成int串
   * @example 0x30 31 30 32 38 38 38 38   -> 0x88882010
   * @param value 输入8位二进制数据
   * @param params 不需要
   * @param buf 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["HEXSTRULInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      uint8_t buf_temp[8];
      switch (param.count) {
        case 2:
          for (auto i = 0; i < 1; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = buf_temp[0];
          break;
        case 4:
          for (auto i = 0; i < 2; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int64_t)((int)buf_temp[1] << 8 | (int)buf_temp[0]);
          break;
        case 8:
          for (auto i = 0; i < 4; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int64_t)((int64_t)buf_temp[3] << 24 | (int)buf_temp[2] << 16 | (int)buf_temp[1] << 8 | (int)buf_temp[0]);
          break;
        case 16:
          for (auto i = 0; i < 8; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int64_t)((int64_t)buf_temp[7] << 56 | (int64_t)buf_temp[6] << 48 | (int64_t)buf_temp[5] << 40 | (int64_t)buf_temp[4] << 32 |
                          (int64_t)buf_temp[3] << 24 | (int)buf_temp[2] << 16 | (int)buf_temp[1] << 8 | (int)buf_temp[0]);
          break;

        default:
          break;
      }
      value = res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief HEXSTRSBInt  有符号大端格式：将int字符串转换成int串
   * @example 0x38 38 38 38 32 30 31 30   -> -0x7777DFF0
   * @param value 输入8位二进制数据
   * @param params 不需要
   * @param buf 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["HEXSTRSBInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      uint8_t buf_temp[8];
      switch (param.count) {
        case 2:
          for (auto i = 0; i < 1; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int8_t)buf_temp[0];
          break;
        case 4:
          for (auto i = 0; i < 2; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int16_t)(buf_temp[0] << 8 | buf_temp[1]);
          break;
        case 8:
          for (auto i = 0; i < 4; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int32_t)(buf_temp[0] << 24 | buf_temp[1] << 16 | buf_temp[2] << 8 | buf_temp[3]);
          break;
        case 16:
          for (auto i = 0; i < 8; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = ((int64_t)buf_temp[0] << 56 | (int64_t)buf_temp[1] << 48 | (int64_t)buf_temp[2] << 40 | (int64_t)buf_temp[3] << 32 | buf_temp[4] << 24 |
                 buf_temp[5] << 16 | buf_temp[6] << 8 | buf_temp[7]);
          break;

        default:
          break;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief HEXSTRSLInt  有符号小端格式：将int字符串转换成int串
   * @example 0x31 30 32 30 38 38 38 38   -> -0x7777DFF0
   * @param value 输入8位二进制数据
   * @param params 不需要
   * @param buf 生成的值为8个字节大小的整数
   */
  DecodeFuncMap["HEXSTRSLInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      uint8_t buf_temp[8];
      switch (param.count) {
        case 2:
          for (auto i = 0; i < 1; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int8_t)buf_temp[0];
          break;
        case 4:
          for (auto i = 0; i < 2; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int16_t)(buf_temp[1] << 8 | buf_temp[0]);
          break;
        case 8:
          for (auto i = 0; i < 4; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = (int32_t)(buf_temp[3] << 24 | buf_temp[2] << 16 | buf_temp[1] << 8 | buf_temp[0]);
          break;
        case 16:
          for (auto i = 0; i < 8; i++) {
            uint8_t a = uint8_t(TwoHexCharToChar(valBuffer[2 * i], valBuffer[2 * i + 1]));
            buf_temp[i] = a;
          }
          res = ((int64_t)buf_temp[7] << 56 | (int64_t)buf_temp[6] << 48 | (int64_t)buf_temp[5] << 40 | (int64_t)buf_temp[4] << 32 | buf_temp[3] << 24 |
                 buf_temp[2] << 16 | buf_temp[1] << 8 | buf_temp[0]);
          break;

        default:
          break;
      }
      value = (int64_t)res;
      return 0;
    };

    return bf;
  };

  /**
   * @brief L2 无符号交换高位两字节和低位两字节
   * @example 0x01 02 03 04 -> 0x03 04 01 02
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为四个字节大小的整数
   */
  DecodeFuncMap["L2"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      value = (int64_t)((int)valBuffer[2] << 24 | (int)valBuffer[3] << 16 | (int)valBuffer[0] << 8 | (int)valBuffer[1]);
      // res = data[2] << 24 | data[3] << 16 | data[0] << 8 | data[1];
      return 0;
    };

    return bf;
  };
  /**
   * @brief L2SInt16 有符号编码成两字节后交换高低字节
   * @example 0x01 02 -> -0x02 01
   * @param value 输入的值为整数，只取最后两个字节
   * @param params 不需要
   * @param buf 生成的值为四个字节大小的整数
   */
  DecodeFuncMap["L2SInt16"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      res = (int64_t)((int)valBuffer[0] | (int)valBuffer[1] << 8);
      if ((res & 0x8000) == 0x8000) {
        value = (~res + 1 & 0x7FFF) * -1;
        return 0;
      }
      value = res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief L2SInt32 有符号交换高位两字节和低位两字节
   * @example 0xFF F0 FF FF -> 0xFF FF FF F0 = -16
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为四个字节大小的整数
   */
  DecodeFuncMap["L2SInt32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int64_t res = 0;
      res = (int64_t)((int)valBuffer[2] << 24 | (int)valBuffer[3] << 16 | (int)valBuffer[0] << 8 | (int)valBuffer[1]);
      if ((res & 0x80000000) == 0x80000000) {
        value = (~res + 1 & 0x7FFFFFFF) * -1;
        return 0;
      }
      value = res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief L2Float 32位浮点型（小端）
   * @example 0x00, 0x00, 0xc1, 0x48 -> -12.5
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为浮点型数
   */
  DecodeFuncMap["L2Float"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int tempval;
      tempval = (((int)valBuffer[2]) << 24 | ((int)valBuffer[3]) << 16 | ((int)valBuffer[0]) << 8 | ((int)valBuffer[1]));
      float res = (*(float *)&tempval);
      value = (double)res;
      return 0;
    };

    return bf;
  };
  /**
   * @brief JKQFloat30 浮点型
   * @example 0xC8, 0x80, 0x00 -> -20
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为浮点型数
   */
  DecodeFuncMap["JKQFloat30"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      int16_t val_temp = 0;
      float targetValue = 0;
      val_temp = valBuffer[0] | ((valBuffer[1] & 0x7F) << 8);
      int8_t signValue = 1;
      //取符号位
      if ((valBuffer[1] & 0x80) == 0x80) {  //表示负
        signValue = -1;
      }
      if (valBuffer[2] == 0x01) {
        targetValue = val_temp * 0.01 * signValue;
      } else {
        targetValue = val_temp * 0.1 * signValue;
      }
      value = (double)targetValue;
      return 0;
    };

    return bf;
  };
  /**
   * @brief XTDFloat32 新泰达32位浮点型
   * @example 0x87, 0x92, 0x00, 0x00 -> -73
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为浮点型数
   */
  DecodeFuncMap["XTDFloat32"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      uint64_t tmpVal;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }

      int32_t tempV = 0;
      float targetValue = 0;
      tempV = ((int32_t)valBuffer[1] << 16) + ((int32_t)valBuffer[2] << 8) + (int32_t)valBuffer[3];
      int8_t signValue = (valBuffer[0] & 0x80) ? -1 : 1;
      int8_t signExp = (valBuffer[0] & 0x40) ? -1 : 1;  //阶码符号位
      int exp = valBuffer[0] & 0x3F;                    //阶码
      if (signExp == 1) {
        targetValue = (float)(tempV << exp);
      } else {
        targetValue = (float)(tempV >> exp);
        float tail = (float)(tempV & (tempV << (32 - exp) >> (32 - exp)));  //小数部分
        while (1) {
          if (tail >= 1) {
            tail *= 0.1;
          } else {
            break;
          }
        }

        targetValue += tail;
      }
      value = (double)targetValue * signValue;
      return 0;
    };

    return bf;
  };
  /**
   * @brief BytesOneInt  santa函数，输入二进制字符串，如”1010"，输出对应的int数值
   * @example  BytesOneInt(7): "10101010" -> 1 ；BytesOneInt(1,3): "1100" -> 6
   * @param buf  输入为字符数组，组成字符串
   * @param params 参数格式1：(pos)；参数格式2：(start,end)
   * @param value 生成的值为int64
   */
  DecodeFuncMap["BytesOneInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int start = -1;
    int end = -1;
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "BytesOneInt")) {
        continue;
      }
      if (start < 0) {
        absl::SimpleAtoi(arg, &start);
      } else {
        absl::SimpleAtoi(arg, &end);
      }
    }
    if (end < 0) {
      end = start;
    }

    if (end < start) {
      std::swap(end, start);
    }

    auto bf = [start, end](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      int64_t res = 0;
      uint64_t tmpVal = 0;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (start < 0) {
        if (valBuffer[param.count - param.bitoffset - 1] == '1') res = res | 1;
      } else {
        for (int i = end - 1; i > start - 1; i--) {
          res = res << 1;
          if (valBuffer[i] == '1') {
            res = res | 1;
          }
        }
      }

      value = res;

      return 0;
    };
    return bf;
  };

  /**
   * @brief SantakStr  将输入数据指定范围内（start，end）的空格字符都替换为replace_char
   * @example  SantakStr(1,4,6): 0x31 20 32 20 33 20 34 -> 0x31 36 32 36 33
   * @param buf  输入为字符数组，组成字符串
   * @param params 参数格式：(start, end, replace_char)
   * @param value 生成的值为字符串
   */
  DecodeFuncMap["SantakStr"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    int start = -1;
    int end = -1;
    std::string rep_str = "";
    for (const auto &arg : args) {
      if (arg == "pspot" || (arg == "SantakStr")) {
        continue;
      }
      if (start < 0) {
        absl::SimpleAtoi(arg, &start);
      } else if (end < 0) {
        absl::SimpleAtoi(arg, &end);
      } else {
        rep_str = arg;
      }
    }
    if (start < 0) {
      start = 0;
      end = 0;
    }
    --start;
    auto bf = [start, end, rep_str](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      if (start < 0 || end < 0) return -1;
      int64_t res = 0;
      uint64_t tmpVal = 0;
      uint8_t *valBuffer = (uint8_t *)(buf + param.offset);
      if (param.bitcount > 0) {
        valBuffer = PreOffset(param, buf, tmpVal);
      }
      try {
        std::string result;
        for (int i = start; i < end + 1; i++) {
          result += valBuffer[i];
        }
        std::string res = absl::StrReplaceAll(result, {{" ", rep_str}});

        value = res;
        return 0;
      } catch (...) {
        return -1;
      }
    };
    return bf;
  };

  /**
   * @brief Snmp Codec
   * @example
   * @param buf  输入为8位二进制数据
   * @param params 不需要
   * @param value 生成的值为浮点型数
   */
  DecodeFuncMap["Dummy"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    auto bf = [](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int { return 0; };

    return bf;
  };

  /**
   * @brief JsonInt json中的数据输出为int类型数据
   * @example
   * @param buf
   * @param params 需要寻找的字段
   * @param value 生成的值为八个字节大小的整数
   */
  DecodeFuncMap["JsonInt"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    std::string tag;
    for (const auto &a : args) {
      if (!a.empty() && a != "JsonInt") {
        tag = a;
        break;
      }
    }

    auto bf = [tag](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      std::vector<std::string_view> params = absl::StrSplit(tag, absl::ByAnyChar(R"(:：)"), absl::SkipEmpty());

      value = JsonParser(params, buf, param.count);
      if (value.index() == 2) return -1;
      return 0;
    };

    return bf;
  };

  /**
   * @brief JsonFloat json中的数据输出为float类型数据
   * @example
   * @param buf
   * @param params 需要寻找的字段
   * @param value 生成的值为八个字节大小的double数据
   */
  DecodeFuncMap["JsonFloat"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    std::string tag;
    for (const auto &a : args) {
      if (!a.empty() && a != "JsonFloat") {
        tag = a;
        break;
      }
    }
    auto bf = [tag](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      std::vector<std::string_view> params = absl::StrSplit(tag, absl::ByAnyChar(R"(:：)"), absl::SkipEmpty());

      value = JsonParser(params, buf, param.count);
      if (value.index() == 2) return -1;
      return 0;
    };

    return bf;
  };
  /**
   * @brief JsonString json中的数据输出为string类型数据
   * @example
   * @param buf
   * @param params 需要寻找的字段
   * @param value 生成的值为字符串
   */
  DecodeFuncMap["JsonString"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    std::string tag;
    for (const auto &a : args) {
      if (!a.empty() && a != "JsonString") {
        tag = a;
        break;
      }
    }
    auto bf = [tag](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      std::vector<std::string_view> params = absl::StrSplit(tag, absl::ByAnyChar(R"(:：)"), absl::SkipEmpty());

      value = JsonParser(params, buf, param.count);
      return 0;
    };

    return bf;
  };
  /**
   * @brief DacJsonParse json中的数据输出为int/float/string类型数据，对于门禁有些字段需要特殊处理
   * @example
   * @param buf
   * @param params 需要寻找的字段
   * @param value 生成的值为字符串
   */
  DecodeFuncMap["DacJsonParse"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    std::string tag;
    for (const auto &a : args) {
      if (!a.empty() && a != "DacJsonParse") {
        tag = a;
        break;
      }
    }
    auto bf = [tag](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      std::vector<std::string_view> params = absl::StrSplit(tag, absl::ByAnyChar(R"(:：)"), absl::SkipEmpty());

      auto ret = DacJsonParser(params, buf, param.count, value);
      return ret;
    };

    return bf;
  };
  /**
   * @brief DacAlarmParse 需要对于门禁告警做一些特殊处理，以后门禁如果直接提供相关数据该方法可以去掉
   * @example
   * @param buf
   * @param params 需要寻找的字段
   * @param value 生成的值为字符串
   */
  DecodeFuncMap["DacCustomParse"] = [](const std::vector<std::string_view> &args) -> DecodeFunc {
    std::string tag;
    for (const auto &a : args) {
      if (!a.empty() && a != "DacCustomParse") {
        tag = a;
        break;
      }
    }
    auto bf = [tag](const uint8_t *buf, const CodecParam &param, IntDoubleString &value) -> int {
      std::vector<std::string_view> params = absl::StrSplit(tag, absl::ByAnyChar(R"(:：)"), absl::SkipEmpty());

      auto ret = DacCustomParser(params, buf, param.count, value);
      return ret;
    };

    return bf;
  };
}
}  // namespace codec
}  // namespace drivers