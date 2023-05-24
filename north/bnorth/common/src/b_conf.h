//基础通用配置，系统性能配置、文件等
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

//文件相对BNorthHome的路径
struct FileConf {
  std::string initMap;      //初始化点表
  std::string indexConfig;  //索引配置文件
  std::string ftpConfig;
  XPACK(O(initMap, indexConfig, ftpConfig));
};

struct BNorthConf {
  std::string BNorthHome;  //配置文件根目录，带上/，如/xbrother/app/xtemplate/norths/CTCBNorth/
  ServerConf serverConf;   //服务配置，可以根据实际设备性能调整
  ClientConf clientConf;   //客户端配置
  FileConf fileConf;       //文件路径配置
  XPACK(O(BNorthHome, serverConf, clientConf, fileConf));
};