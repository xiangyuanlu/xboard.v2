#include "spot_parse.h"

#include <absl/strings/str_split.h>

#include <string_view>

#include "board.h"
#include "codec/codec_manager.h"

using namespace std;
using namespace drivers::codec;

BinarySpotParser::BinarySpotParser() {}

BinarySpotParser::BinarySpotParser(std::shared_ptr<Board> brd, std::string &parseParam, int mode, const std::string &converterParam, double coefficient) {
  coefficient_ = coefficient;

  std::vector<std::string_view> params =
      absl::StrSplit(absl::StripLeadingAsciiWhitespace(parseParam), absl::MaxSplits(absl::ByAnyChar("(（"), 1), absl::SkipEmpty());

  if (params.size() > 0) {
    std::string funcName = std::string(params[0]);
    encode_ = codecmanager::GetInstance().GetEncode(funcName);
    decode_ = codecmanager::GetInstance().GetDecode(funcName);
  }

  brd_ = brd;
  convert_mode_ = mode;
  converter_param_ = converterParam;
}

BinarySpotParser::~BinarySpotParser() {}

bool BinarySpotParser::Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) {
  auto rc = decode_(data + codecparam.offset, codecparam, result);

  if (rc != 0) return false;
  if (convert_mode_ < 0) return true;

  if (convert_mode_ == 0) {
    auto brdP = brd_.lock();
    if (brdP != nullptr) {
      auto [val, rc] = brdP->calcExpr->Compute(
          converter_param_, [&](int idx) -> auto {
            if (idx == 0) {
              switch (result.index()) {
                case 0:
                  return static_cast<double>(std::get<0>(result));
                  break;

                case 1:
                  return std::get<1>(result);
                  break;

                case 2:
                  return 0.0;
                  break;
              }
            }
            return brdP->GetSpotValue(idx - 1);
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
          converter_param_, [&](int idx) -> auto {
            if (idx == 0) {
              switch (result.index()) {
                case 0:
                  return static_cast<double>(std::get<0>(result));
                  break;

                case 1:
                  return std::get<1>(result);
                  break;

                case 2:
                  return 0.0;
                  break;
              }
            }
            return brdP->GetSpotValue(idx - 1);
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

bool BinarySpotParser::ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) { return true; }