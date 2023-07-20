// 全局配置（PS：部分信息来源于配置，部分来源于页面
#pragma once

#include <memory>

#include "src/b_conf.h"
#include "webservice/soap_server_option.h"

struct SUInfoConf {
  std::string FSUID;     // FSU ID号
  std::string FSUIP;     // FSU的内网IP
  std::string FSUMAC;    // FSU的MAC地址
  std::string FSUVER;    // FSU版本号
  std::string SiteID;    // 所属站点编码
  std::string SiteName;  // 设备所在的站点名称
  std::string RoomID;    // FSU物理机房编码
  std::string RoomName;  // 设备所在的机房名称
};

struct DebugConf {
  std::set<std::string> commandList;  //可以调试的报文类型
  int debugInterval;                  //调试报文周期
  int registerCycle;                  //注册失败时的注册周期
  bool varifySign;                    //验证签名
  XPACK(O(commandList, debugInterval, registerCycle, varifySign));
};

struct HeartbeatConf {
  int regularCycle;       //正常心跳周期
  int disconnectedCycle;  //通信异常后的心跳周期
  int failureThreshold;   //心跳失败触发异常的次数
  int perRetryTimes;      //每次心跳的重试次数
  XPACK(O(regularCycle, disconnectedCycle, failureThreshold, perRetryTimes));
};

struct AlarmConf {
  int unreportedMaxCount;       //未上报告警保留最大条数
  int unreportedRetentionHour;  //未上报告警保留最大时长
  int maxCountPerUpload;        //每次上报的最大告警数量
  int reUploadInterval;         //重新上报周期，秒
  int uploadInterval;           //当前告警上报周期,毫秒
  int bufferInterval;           //缓冲间隔,毫秒
  XPACK(O(unreportedRetentionHour, unreportedMaxCount, maxCountPerUpload, uploadInterval, reUploadInterval,
          bufferInterval));
};

struct HNEPConf {
  BCommonConf commonConf;
  SUInfoConf localInfoConf;
  DebugConf debugConf;
  HeartbeatConf heartbeatConf;
  AlarmConf alarmConf;
  std::shared_ptr<SoapServerOption> serverOption;  //端口、路径、白名单
  XPACK(O(commonConf, localInfoConf, debugConf, heartbeatConf, alarmConf));
};
