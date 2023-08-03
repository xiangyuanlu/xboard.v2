#pragma once

#include "HNEP_client_center.h"
#include "HNEP_conf.h"
#include "HNEP_rule_center.h"
#include "HNEP_rule_dispatch.h"
#include "HNEP_server.h"
#include "alarm/b_alarm_mgr.h"
#include "hnep_resource/HNEP_resource_mgr.h"
#include "resource/spot_cache.h"
#include "src/b_ftp_mgr.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

//提供一个模块上下文来供不同模块进行交互，由调度中心center控制生命周期
//本质是一个全局实例，与center生命周期相同,不必当心内存管理
class HNEPContext {
  friend class HNEPCenter;

 public:
  HNEPContext()
      : cfg(nullptr),
        spotCache(nullptr),
        resourceMgr(nullptr),
        alarmMgr(nullptr),
        storageMgr(nullptr),
        ftpServerMgr(nullptr),
        server(nullptr),
        clientMgr(nullptr),
        ruleMgr(nullptr) {}

  HNEPContext(HNEPConf* incfg, SpotCache* inspotCache, HNEPResourceMgr* inresourceMgr, BAlarmMgr* inalarmMgr,
              StorageMgr* instorageMgr, BFtpServerMgr* inftpServerMgr, HNEPServer* inserver,
              HNEPClientCenter* inclientMgr, HNEPRuleDispatch* inruleMgr)
      : cfg(incfg),
        spotCache(inspotCache),
        resourceMgr(inresourceMgr),
        alarmMgr(inalarmMgr),
        storageMgr(instorageMgr),
        ftpServerMgr(inftpServerMgr),
        server(inserver),
        clientMgr(inclientMgr),
        ruleMgr(inruleMgr) {}

  HNEPConf* cfg;                 //配置
  SpotCache* spotCache;          //测点
  HNEPResourceMgr* resourceMgr;  //资源

  BAlarmMgr* alarmMgr;          //告警
  StorageMgr* storageMgr;       //存储
  BFtpServerMgr* ftpServerMgr;  // FTP服务
  HNEPServer* server;           //服务端
  HNEPClientCenter* clientMgr;  //客户端
  HNEPRuleDispatch* ruleMgr;    //规则

 protected:
  void Clear();
};

}  // namespace xboard
}  // namespace xbrother