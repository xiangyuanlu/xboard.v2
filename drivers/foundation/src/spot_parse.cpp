#include "spot_parse.h"

#include "board.h"
#include "codec/codec_manager.h"
using namespace std;
using namespace drivers::codec;

BinarySpotParser::BinarySpotParser() {}

BinarySpotParser::BinarySpotParser(const std::string &parseParam, const std::string &converterParam, double coefficient) {
  coefficient_ = coefficient;
  string parseFuncName = parseParam.substr(0, parseParam.find("("));
  encode_ = codecmanager::GetInstance().GetEncode(parseFuncName);
  decode_ = codecmanager::GetInstance().GetDecode(parseFuncName);
  converter_param_ = converterParam;
}

BinarySpotParser::~BinarySpotParser() {}

bool BinarySpotParser::Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) {
  auto rc = decode_(data + codecparam.offset, codecparam, result);

  if (false != converter_param_.empty()) {
    auto brdP = brd_.lock();
    if (brdP != nullptr) {
      auto [val, rc] = brdP->calcExpr->Compute(
          converter_param_, [](int idx) -> auto { return 0; });

      if (rc == 0) {
        result = val;
      }
    }
  }
  return true;
}

bool BinarySpotParser::ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) { return true; }