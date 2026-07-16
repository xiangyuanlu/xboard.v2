#include "spot_parse.h"

#include <absl/strings/str_split.h>

#include <cmath>
#include <iostream>
#include <string_view>

#include "board.h"
#include "codec/codec_manager.h"
#include "log/log.h"
using namespace std;
using namespace drivers::codec;

BinarySpotParser::BinarySpotParser() {}

BinarySpotParser::BinarySpotParser(std::shared_ptr<Board> brd, std::string &parseParam, int mode, const std::string &converterParam, double coefficient,
                                   int bitOffset, int bitSize, bool decodeMode) {
  coefficient_ = coefficient;

  if (decodeMode) {
    decode_ = codecmanager::GetInstance().GetDecode(parseParam);
  } else {
    encode_ = codecmanager::GetInstance().GetEncode(parseParam);
  }

  brd_ = brd;
  convert_mode_ = mode;
  converter_param_ = converterParam;
  funcName_ = parseParam;
  codecparam.bitoffset = bitOffset;
  codecparam.bitcount = bitSize;
}

BinarySpotParser::~BinarySpotParser() {}

bool BinarySpotParser::Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) {
  if (decode_ != nullptr) {
    auto rc = decode_(data, codecparam, result);

    if (rc != 0) return false;

    int typeIdx = result.index();
    if (Transfunc(result)) {
      if (coefficient_ != 1) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result) * coefficient_;
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result) * coefficient_;
            result = rV;
          } break;
          case 2: {
            try
            {
              double rV = std::stod(std::get<2>(result)) * coefficient_;
              result = rV;
            }
            catch(const std::exception& e)
            {
              result = -99998.0;
              Error("BinarySpotParser Parse stod catch result_srt:{}  e:{}", std::get<2>(result), e.what());
            }
          } break;
        }
      }
      return true;
    }
  } else if (encode_ != nullptr) {

    if (Transfunc(result) == false) return false;
    if (coefficient_ != 1) {
      switch (result.index()) {
        case 0: {
          double rV = std::get<0>(result) * coefficient_;
          result = rV;
        } break;
        case 1: {
          double rV = std::get<1>(result) * coefficient_;
          result = rV;
        } break;
      }
    }
    if (encode_(result, codecparam, (uint8_t *)data)) return false;

    return true;
  }
  // Error("board:{} decode or encode function ({}) find null!", brd_.lock()->board_info_->resource_id, funcName_);
  return false;
}

bool BinarySpotParser::ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) { return true; }

bool BinarySpotParser::Transfunc(std::variant<int64_t, double, std::string> &result) {
  if (convert_mode_ < 0) return true;

  if (convert_mode_ == 0) {
    auto brdP = brd_.lock();
    if (brdP != nullptr) {
      auto [val, rc] = brdP->calcExpr->Compute(
          converter_param_, [&](int idx) -> std::variant<int64_t, double, std::string> {
            if (idx == 0) {
              return result;
              // switch (result.index()) {
              //   case 0:
              //     return static_cast<double>(std::get<0>(result));

              //   case 1:
              //     return std::get<1>(result);

              //   case 2:
              //     return 0.0;
              // }
            }
            return brdP->GetSpotValue(idx);
          });

      if (rc == 0) {
        result = val;
        return true;
      }

      return false;
    }
  } else if (convert_mode_ == 1) {
    auto brdP = brd_.lock();
    if (brdP != nullptr) {
      auto lua_engine = reinterpret_cast<LuaEngine*>(brdP->calcLua.get());
      if (lua_engine != nullptr) {
        auto [val, rc] = lua_engine->ComputeLUA(converter_param_, [&](int idx) -> std::variant<int64_t, double, std::string> {
          if (idx == 0) {
            return result;
          }
          return brdP->GetSpotValue(idx);
        });
      if (rc == 0) {
        result = val;
        return true;
      }
      }else{
        auto [val, rc] = brdP->calcLua->Compute(
          converter_param_, [&](int idx) -> std::variant<int64_t, double, std::string> {
            if (idx == 0) {
              return result;
            }
            return brdP->GetSpotValue(idx);
          });
      if (rc == 0) {
        result = val;
        return true;
      }
      }
      return false;
    }
  }

  return true;
}
int BinarySpotParser::RecaculateParam(int bitOffset, int size) {
  int byteOffset = bitOffset / 8;
  codecparam.offset = byteOffset;
  codecparam.count = size;
  codecparam.bitoffset = bitOffset - byteOffset * 8 + codecparam.bitoffset;

  return 0;
}