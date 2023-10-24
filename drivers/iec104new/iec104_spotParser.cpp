#include "iec104_spotParser.h"

#include <absl/strings/str_split.h>

#include <cmath>
#include <iostream>
#include <string_view>

#include "board.h"
#include "codec/codec_manager.h"
#include "log/log.h"

Iec104spotParser::Iec104spotParser() {}

Iec104spotParser::Iec104spotParser(std::shared_ptr<Board> brd, int mode, const std::string &converterParam, double coefficient) {
  coefficient_ = coefficient;

  brd_ = brd;
  convert_mode_ = mode;
  converter_param_ = converterParam;
}

Iec104spotParser::~Iec104spotParser() {}

bool Iec104spotParser::Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) {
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
      }
    }
    return true;
  }

  Error("board:{} transformFunc {} execute error!", brd_.lock()->board_info_->resource_id, converter_param_);
  return false;
}

bool Iec104spotParser::ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) { return true; }

bool Iec104spotParser::Transfunc(std::variant<int64_t, double, std::string> &result) {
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
      auto [val, rc] = brdP->calcLua->Compute(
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
  }

  return true;
}