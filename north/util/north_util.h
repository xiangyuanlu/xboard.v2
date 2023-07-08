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

#include "internal/app/event/event_struct.h"
#include "internal/pkg/proto/event/event.pb.h"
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
  static std::string EncodeByProtobuf(std::shared_ptr<SpotValue> boardInfo,
                                      std::shared_ptr<std::vector<SpotValue>> spotValue);
  static std::string EncodeByJson(std::shared_ptr<SpotValue> boardInfo,
                                  std::shared_ptr<std::vector<SpotValue>> spotValue);
  static std::string EncodeEventToPB(std::shared_ptr<EventInfo> eventInfo);
  static std::string EncodeEventToJS(std::shared_ptr<EventInfo> eventInfo);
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
