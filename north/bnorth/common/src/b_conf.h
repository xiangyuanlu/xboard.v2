//基础通用配置，系统性能配置、文件等
#pragma once
#include <string>

#include "third_party/xpack-1.0.2/json.h"

struct ServerConf {
  int processThreadNum;    //处理请求的线程数量
  std::string SUwsdlName;  // SU的webservice wsdl文件名称
  XPACK(O(processThreadNum, SUwsdlName));
};

struct ClientConf {
  int requestTimeOut;       //请求超时时间
  int simultaneousHttpNum;  //一个客户端允许存在的http客户端数量
  std::string SCwsdlName;   // SC的webservice wsdl文件名称
  XPACK(O(requestTimeOut, simultaneousHttpNum, SCwsdlName));
};

//文件相对BNorthHome的路径
struct FileConf {
  std::string initMap;      //初始化点表名称
  std::string indexConfig;  //索引配置文件名称
  std::string ftpConfig;
  std::string linkSchema;      //连接信息schema
  std::string commandSchema;   //指令schema
  std::string defaultCmdArgs;  //默认指令参数目录
  XPACK(O(initMap, indexConfig, ftpConfig, linkSchema, commandSchema, defaultCmdArgs));
};

struct BCommonConf {
  std::string BNorthHome;  //配置文件根目录，带上/，如/xbrother/app/xtemplate/norths/CTCBNorth/
  ServerConf serverConf;   //服务配置，可以根据实际设备性能调整
  ClientConf clientConf;   //客户端配置
  FileConf fileConf;       //文件路径配置
  XPACK(O(BNorthHome, serverConf, clientConf, fileConf));
};