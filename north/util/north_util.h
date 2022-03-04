#pragma once
#include <iostream>
#include <string>
#include <vector>

#include "internal/pkg/proto/north/north.pb.h"
#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"
#include "pkg/util/cmd/Exec.h"
#include "rapidjson-1.1.0/include/rapidjson/document.h"
#include "rapidjson-1.1.0/include/rapidjson/prettywriter.h"
#include "pkg/util/log/log.h"

static char buffer[512 * 1024];

namespace xbrother {
namespace xboard {
class NorthUtil {
  public:
  NorthUtil(/* args */);
  ~NorthUtil();
  static std::vector<std::string> EncodeByProtobufVec(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static std::string EncodeByProtobuf(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static std::string EncodeResourceByProtobuf();
  static std::string GetIP(const std::string& network_name);
  static std::string EncodeByRapidJson(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static std::vector<std::string> EncodeByRapidJsonVec(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
};
}  // namespace xboard
}  // namespace xbrother
