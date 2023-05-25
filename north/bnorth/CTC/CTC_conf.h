// 全局配置（PS：部分信息来源于配置，部分来源于页面
#pragma once

#include <memory>

#include "src/b_conf.h"
#include "webservice/soap_server_conf.h"

struct SUInfoConf {
  std::string SUID;
  std::string SUIP;
  std::string manufacturer;     //制造商
  std::string hardwareModel;    //硬件型号
  std::string hardwareVersion;  //硬件版本号
  std::string softwareVersion;  //软件版本号
  XPACK(O(manufacturer));
};

struct DebugConf {
  std::set<std::string> commandList;  //可以调试的报文类型
  int debugInterval;                  //调试报文周期
  int registerCycle;                  //注册失败时的注册周期
  bool varifySign;                    //验证签名
  bool noRegisterRequired;            //不需要注册也允许向SC采集器主动上报
  XPACK(O(commandList, debugInterval, registerCycle, varifySign, noRegisterRequired));
};

struct CTCConf {
  BCommonConf commonConf;
  SUInfoConf localInfoConf;
  DebugConf debugConf;
  std::shared_ptr<SoapServerConf> runtimeServerConf;  //端口、路径、白名单
  XPACK(O(commonConf, localInfoConf, debugConf));
};
