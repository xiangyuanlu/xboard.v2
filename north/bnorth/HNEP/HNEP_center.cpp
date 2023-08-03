#include "HNEP_center.h"

#include <unistd.h>

#include "HNEP_define.h"
#include "HNEP_util.h"
#include "hnep_storage/hnep_storage_mgr.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/system/system.h"
#include "resource/resource_define.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

//初始化平台、加载配置文件和必须的初始化，以提供平台服务
// PS:只做一次性的初始化，原则上不应该开启任何线程
int HNEPCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;

  if (!InitConfig()) return CONFIG_FILE_NOT_FOUND;
  //必要模块的初始化
  m_resourceMgr = std::make_shared<HNEPResourceMgr>();
  m_clientMgr = std::make_unique<HNEPClientCenter>(m_cfg->commonConf.clientConf, m_cfg->commonConf.BNorthHome);
  auto indexPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.indexConfig;
  auto storagePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.dbConfig;
  auto fileParamPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.fileConfig;
  if (!m_resourceMgr->Init(indexPath, &m_spotCache)) {
    Error("bnorth: resource index config failed, source file:{}", indexPath);
    return CONFIG_ERROR;
  }

  // m_ruleMgr = std::make_unique<HNEPRuleDataMgr>();
  m_storageMgr = std::make_unique<HNEPStorageMgr>(storagePath, fileParamPath, m_cfg->localInfoConf.FSUID);
  m_alarmMgr = std::make_unique<BAlarmMgr>();
  m_ruleMgr = std::make_unique<HNEPRuleDispatch>();

  m_context.spotCache = &m_spotCache;
  m_context.cfg = m_cfg.get();
  m_context.resourceMgr = m_resourceMgr.get();
  m_context.clientMgr = m_clientMgr.get();
  // m_context.ruleMgr = m_ruleMgr.get();
  m_context.storageMgr = m_storageMgr.get();
  m_context.alarmMgr = m_alarmMgr.get();
  m_context.ruleMgr = m_ruleMgr.get();
  m_alarmMgr->Init(m_pl);
  m_apiHelper.Init(&m_context);
  m_ruleMgr->Init(&m_context);
  return SUCCESS_X;
}

//更新北向配置和系统启动时均会调用
int HNEPCenter::UpdateOption(const XnorthOption& option) {
  Info("bnorth: UpdateOption:\n{}", option.DebugString());
  auto clientPtr = m_clientMgr->GetClient(option.id());
//先检查TF卡
#ifndef __x86_64
  if (!clientPtr && "RBC02-PRO" != m_cfg->localInfoConf.hardwareModel && bnorth_util::GetTFCard().empty()) {
    Error("Add bnorth error: neither RBC02-PRO or TF card available!");
    return NORTH_UPD_NO_TF_CARD_ERROR;
  }
#endif
  nlohmann::json optionJson;
  try {
    optionJson = nlohmann::json::parse(option.option());
  } catch (const std::exception& e) {
    Error("bnorth: parse option error:{}", e.what());
    return PARAMS_ERROR;
  };

  auto FSU_wsdlNameIt = optionJson.find(HNEPDefine::FSU_WSDL);
  //检查是否重复创建
  if (FSU_wsdlNameIt != optionJson.end() && clientPtr) {
    //只有在创建时上传SU WSDL文件，如果文件名存在且客户端也存在，则认为冲突
    Error("bnorth: confilct id: ", option.id());
    return NORTH_ALREAD_EXIST;
  }
  auto SC_wsdlNameIt = optionJson.find(HNEPDefine::SC_WSDL);
  auto initMapNameIt = optionJson.find(HNEPDefine::INIT_MAP);
  //在前端页面重复提交时检查文件：如果文件名提示更新了文件，则检查相应文件是否存在
  if (((FSU_wsdlNameIt != optionJson.end()) && (*FSU_wsdlNameIt != m_cfg->commonConf.serverConf.SUwsdlName))) {
    if (HNEPDefine::DEFAULT_FILE_NAME == *FSU_wsdlNameIt) return CONFIG_FILE_NOT_FOUND;
    auto path = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
    if (access(path.c_str(), F_OK) != F_OK) {
      Error("bnorth: FSU wsdl file should be uploaded but {} not found", path);
      return CONFIG_FILE_NOT_FOUND;
    }
  }
  if (((SC_wsdlNameIt != optionJson.end()) && (*SC_wsdlNameIt != m_cfg->commonConf.clientConf.SCwsdlName))) {
    if (HNEPDefine::DEFAULT_FILE_NAME == *SC_wsdlNameIt) return CONFIG_FILE_NOT_FOUND;
    // SC WSDL文件,此时再放到对应客户端目录下,防止ID冲突前移动导致文件丢失
    auto path = m_cfg->commonConf.BNorthHome + "temp/" + m_cfg->commonConf.clientConf.SCwsdlName;
    if (access(path.c_str(), F_OK) == F_OK) {
      std::string targetDir = m_cfg->commonConf.BNorthHome + option.id() + "/";
      std::string cmd = "mkdir -p " + targetDir + ";mv " + path + " " + targetDir;
      if (0 != system(cmd.c_str())) {
        Error("bnorth: execute command {} to mv SC wsdl file error", cmd);
        return CONFIG_ERROR;
      }
    }
  }
  if (((initMapNameIt != optionJson.end()) && (*initMapNameIt != m_cfg->commonConf.fileConf.initMap))) {
    if (HNEPDefine::DEFAULT_FILE_NAME == *initMapNameIt) return CONFIG_FILE_NOT_FOUND;
    auto path = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
    if (access(path.c_str(), F_OK) != F_OK) {
      Error("bnorth: config mapper file should be uploaded but {} not found", path);
      return CONFIG_FILE_NOT_FOUND;
    }
  }

  if (!InitModule()) return CONFIG_ERROR;
  if (!UpdateGlobalOption(optionJson)) return CONFIG_ERROR;
  if (!m_server->UpdateOption(optionJson)) return CONFIG_ERROR;
  m_storageMgr->UpdateSUID(m_cfg->localInfoConf.FSUID);
  optionJson["name"] = option.name();  //提供给Client客户端使用
  if (clientPtr) {
    if (!clientPtr->UpdateOption(optionJson)) return CONFIG_ERROR;
  } else {
    if (!m_clientMgr->AddClient(option.id(), optionJson)) return CONFIG_ERROR;
  }

  return StartPlatformThreads();
}

//删除北向配置
int HNEPCenter::DeleteOption(const XnorthOption& option) {
  m_clientMgr->DeleteClient(option.id());
  if (m_clientMgr->Empty()) {
    Release();
  }
  return SUCCESS_X;
}

//系统退出时，停止所有北向并释放资源
int HNEPCenter::FreeNorth() {
  //只需Stop不能Release
  Stop();
  m_clientMgr->StopAlarmThread();
  return SUCCESS_X;
}

bool HNEPCenter::Control(const std::string& resourceID, const std::string& sValue, std::string& errResult) {
  auto res = BPlatform::Control(resourceID, sValue);
  if (res == SUCCESS_X) return true;
  // errResult = res == PARAMS_ERROR ? EnmuFailure::CTRL_PARA_ERROR : EnmuFailure::OTHER_ERROR;
  return false;
}

void HNEPCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  if (eventInfo->state.status == Status::Born) {
    m_alarmMgr->AddActiveAlarm(*eventInfo);
  } else if (eventInfo->state.status == Status::Recover) {
    m_alarmMgr->DelActiveAlarm(*eventInfo);
  }
  auto alarmInfo = hnep_util::EventInfo2TAlarmInfo(eventInfo);
  if (nullptr == alarmInfo) {
    Error("bnorth: unresolvable event ruleID:{}, skip to upload", eventInfo->ruleId);
    return;
  }
  m_clientMgr->DispatchAlarm(alarmInfo);
}

bool HNEPCenter::InitConfig() {
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/HNEPBNorth/config.json";
#else
      "/xbrother/app/xtemplate/norths/HNEPBNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != F_OK) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return false;
  }
  //应用配置
  m_cfg = std::make_unique<HNEPConf>();
  m_cfg->serverOption = std::make_shared<SoapServerOption>();
  xpack102::json::decode_file(cfgFilePath, *m_cfg);
  //创建临时目录
  std::string cmd = "mkdir -p " + m_cfg->commonConf.BNorthHome + "temp";
  system(cmd.c_str());
  m_cfg->localInfoConf.FSUMAC = "待获取MAC地址";
  m_cfg->localInfoConf.FSUVER = util::GetAU02Version();
  return true;
}

//初始化资源
//初始化耗时操作
//在服务真正被启用时调用，以开启业务
bool HNEPCenter::InitModule() {
  if (initialized) return true;

  auto suWsdlPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
  auto ftpCfgPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.ftpConfig;
  auto initMapPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;

  m_server = std::make_unique<HNEPServer>(m_cfg->commonConf.serverConf.processThreadNum, suWsdlPath);
  m_ftpServerMgr = std::make_unique<BFtpServerMgr>(ftpCfgPath);

  m_context.server = m_server.get();
  m_context.ftpServerMgr = m_ftpServerMgr.get();

  //注意初始化顺序和可能的失败
  m_storageMgr->Init();
  m_ftpServerMgr->Init();
  m_clientMgr->Init(&m_context);
  m_server->Init(&m_context);

  //初始化时如果为空，则加载一次资源表
  // TODO:资源表解析失败时的容错
  if (m_resourceMgr->Empty() && !m_resourceMgr->LoadCSVResource(initMapPath)) {
    return false;
  }

  initialized = true;
  return true;
}

bool HNEPCenter::Stop() {
  m_server->Stop();
  //全部交由m_context清理
  m_context.Clear();

  StopPlatformThreads();

  return true;
}

//所有北向被删除时,释放资源,不再使用
int HNEPCenter::Release() {
  Stop();
  m_resourceMgr->Release(m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap);
  m_cfg->serverOption->inputTemplate.clear();
  m_cfg->serverOption->outputTemplate.clear();
  std::string suWsdlPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
  unlink(suWsdlPath.c_str());
  Info("bnorth: all resource release!");
  return SUCCESS_X;
}

//更新全局信息,有冲突或失败时返回false
bool HNEPCenter::UpdateGlobalOption(const nlohmann::json& optionJson) {
  m_cfg->localInfoConf.FSUID = optionJson[HNEPDefine::FSU_ID];
  m_cfg->localInfoConf.FSUIP = optionJson[HNEPDefine::FSU_IP];
  m_cfg->localInfoConf.SiteID = optionJson[HNEPDefine::SITE_ID];
  m_cfg->localInfoConf.SiteName = optionJson[HNEPDefine::SITE_NAME];
  m_cfg->localInfoConf.RoomID = optionJson[HNEPDefine::ROOM_ID];
  m_cfg->localInfoConf.RoomName = optionJson[HNEPDefine::ROOM_NAME];
  return true;
}

}  // namespace xboard
}  // namespace xbrother