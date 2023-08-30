#pragma once

#include "CTCC_client_center.h"
#include "CTCC_conf.h"
#include "CTCC_context.h"
#include "CTCC_rule_dispatch.h"
#include "CTCC_server.h"
#include "alarm/b_alarm_mgr.h"
#include "ctcc_resource/CTCC_resource_mgr.h"
#include "ctcc_smartdoor/ctcc_card_mgr.h"
#include "resource/spot_cache.h"
#include "smartdoor/smartdoor_mgr.h"
#include "src/b_ftp_mgr.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

//提供一个模块上下文来供不同模块进行交互，由调度中心center控制生命周期
//本质是一个全局实例，与center生命周期相同,不必当心内存管理
class CTCCContext {
  friend class CTCCCenter;

 public:
  CTCCContext()
      : cfg(nullptr),
        spotCache(nullptr),
        resourceMgr(nullptr),
        ruleMgr(nullptr),
        alarmMgr(nullptr),
        storageMgr(nullptr),
        ftpServerMgr(nullptr),
        server(nullptr),
        clientMgr(nullptr),
        smartDoorMgr(nullptr),
        cardMgr(nullptr) {}

  CTCCContext(CTCCConf* incfg, SpotCache* inspotCache, CTCCResourceMgr* inresourceMgr, CTCCRuleDispatch* inruleMgr,
              BAlarmMgr* inalarmMgr, StorageMgr* instorageMgr, BFtpServerMgr* inftpServerMgr, CTCCServer* inserver,
              CTCCClientCenter* inclientMgr, SmartDoorMgr* insmartDoorMgr, CTCCCardMgr* incardMgr)
      : cfg(incfg),
        spotCache(inspotCache),
        resourceMgr(inresourceMgr),
        ruleMgr(inruleMgr),
        alarmMgr(inalarmMgr),
        storageMgr(instorageMgr),
        ftpServerMgr(inftpServerMgr),
        server(inserver),
        clientMgr(inclientMgr),
        smartDoorMgr(insmartDoorMgr),
        cardMgr(incardMgr) {}

  CTCCConf* cfg;                 //配置
  SpotCache* spotCache;          //测点
  CTCCResourceMgr* resourceMgr;  //资源
  CTCCRuleDispatch* ruleMgr;     //规则

  BAlarmMgr* alarmMgr;          //告警
  StorageMgr* storageMgr;       //存储
  BFtpServerMgr* ftpServerMgr;  // FTP服务

  CTCCServer* server;           //服务端
  CTCCClientCenter* clientMgr;  //客户端
  SmartDoorMgr* smartDoorMgr;   //智能门禁
  CTCCCardMgr* cardMgr;         //卡管理

 protected:
  void Clear();
};

}  // namespace xboard
}  // namespace xbrother