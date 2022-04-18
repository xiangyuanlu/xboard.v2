#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

// API服务配置，对应api.json
struct ApiConf {
  std::string ip;
  int port;
  int loopThreadNum;

  XPACK(O(ip, port, loopThreadNum));
};

// API服务返回包
struct ApiResponse {
  std::string error_code;
  std::string error_msg;
  std::string data;

  XPACK(O(error_code, error_msg, data));
};

//北向兼容以前的逻辑
struct ApiResponseOld {
  std::string error_code;
  std::string error_msg;
  std::string data;
  int code;
  std::string error;

  XPACK(O(error_code, error_msg, data, code, error));
};

}  // namespace xbrother
