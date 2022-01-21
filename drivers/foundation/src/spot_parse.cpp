#include "spot_parse.h"

#include "codec/codec_manager.h"

using namespace std;
using namespace drivers::codec;

BinarySpotParser::BinarySpotParser() {}

BinarySpotParser::BinarySpotParser(std::string parseParam,
                                   std::string converterParam,
                                   double coefficient) {
  coefficient_ = coefficient;
  string parseFuncName = parseParam.substr(0, parseParam.find("("));
  encode_ = codecmanager::GetInstance().GetEncode(parseFuncName);
  decode_ = codecmanager::GetInstance().GetDecode(parseFuncName);
  converter_param_ = converterParam;
}

BinarySpotParser::~BinarySpotParser() {}

bool BinarySpotParser::Parse(
    const unsigned char *data, size_t t,
    std::variant<int64_t, double, std::string> &result) {
  auto rc = decode_(data + codecparam.offset, codecparam, result);
  return true;
}

bool BinarySpotParser::ParseWithDebug(
    const unsigned char *data, size_t t,
    std::variant<int64_t, double, std::string> &result) {
  return true;
}