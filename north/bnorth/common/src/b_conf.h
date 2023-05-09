//不在页面上，而是使用配置文件的配置
#pragma once
#include <string>

#include "third_party/xpack/json.h"

struct ServerConf {
  int processThreadNum;  //处理请求的线程数量
  XPACK(O(processThreadNum));
};

struct ClientConf {
  int requestTimeOut;       //请求超时时间
  int simultaneousHttpNum;  //一个客户端允许存在的http客户端数量
  XPACK(O(requestTimeOut, simultaneousHttpNum));
};

struct BNorthConf {
  ServerConf serverConf;  //服务配置，可以根据实际设备性能调整
  ClientConf clientConf;  //客户端配置
  XPACK(O(serverConf, clientConf));
};