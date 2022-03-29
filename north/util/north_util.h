#pragma once
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "internal/pkg/proto/north/north.pb.h"
#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"
#include "pkg/util/log/log.h"
#include "rapidjson-1.1.0/include/rapidjson/document.h"
#include "rapidjson-1.1.0/include/rapidjson/prettywriter.h"

static char buffer[512 * 1024];

namespace xbrother {
namespace xboard {
class NorthUtil {
  public:
  NorthUtil(/* args */);
  ~NorthUtil();
  static std::vector<std::string> EncodeByProtobufVec(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static std::string EncodeByProtobuf(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static std::string EncodeByProtobuf(SpotValue* boardInfo, std::vector<SpotValue>* spotValue);
  static std::string EncodeByProtobuf(std::shared_ptr<SpotValue> boardInfo, std::shared_ptr<std::vector<SpotValue>> spotValue);
  static std::string EncodeResourceByProtobuf();
  static std::string EncodeByRapidJson(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static std::string EncodeByRapidJson(std::shared_ptr<SpotValue> boardInfo, std::shared_ptr<std::vector<SpotValue>> spotValue);
  static std::vector<std::string> EncodeByRapidJsonVec(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  static int64_t GetCurTime_ms();
  static int GetSystemTimeCount();
  // TF卡检测
  static bool CheckTF();
  // 获取IP地址
  static std::string getLocalIpBySocket(std::string ip, int port);
  static std::string getLocalIp();
};
}  // namespace xboard
}  // namespace xbrother
