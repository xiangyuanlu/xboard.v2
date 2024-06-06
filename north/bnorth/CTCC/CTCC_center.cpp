#include "CTCC_center.h"

#include <unistd.h>

#include "CTCC_util.h"
#include "ctcc_storage/ctcc_storage_mgr.h"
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
int CTCCCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;

  if (!InitConfig()) return CONFIG_ERROR;
  //必要模块的初始化
  auto storagePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.dbConfig;
  auto fileParamPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.fileConfig;
  m_storageMgr = std::make_unique<CTCCStorageMgr>(storagePath, fileParamPath);
  m_clientMgr = std::make_unique<CTCCClientCenter>(m_cfg->commonConf.clientConf, m_cfg->commonConf.BNorthHome);
  m_resourceMgr = std::make_shared<CTCCResourceMgr>();
  m_ruleMgr = std::make_unique<CTCCRuleDispatch>();
  m_alarmMgr = std::make_unique<BAlarmMgr>();
  m_dacMgr = std::make_unique<CTCCDacMgr>();

  m_context.spotCache = &m_spotCache;
  m_context.dacMgr = m_dacMgr.get();
  m_context.cfg = m_cfg.get();
  m_context.resourceMgr = m_resourceMgr.get();
  m_context.clientMgr = m_clientMgr.get();
  m_context.ruleMgr = m_ruleMgr.get();
  m_context.storageMgr = m_storageMgr.get();
  m_context.alarmMgr = m_alarmMgr.get();

  if (!m_resourceMgr->Init(&m_context) || !m_dacMgr->Init(&m_context)) return CONFIG_ERROR;
  m_dacMgr->SetAdvanceSouthFunc(
      [pl](const std::string& req, std::string& resp) { return pl->AdvanceRPCSouth(req, resp); });
  m_alarmMgr->Init(m_pl);
  m_apiHelper.Init(&m_context);
  m_ruleMgr->Init(&m_context);

  return SUCCESS_X;
}

bool CTCCCenter::GetStdConfig2Ftp() {
  std::string instanceFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.SUConfigInstance;
  std::string stdSPConfigOption = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;
  std::string StdSPDic = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPDic;
  auto GUID = m_cfg->localInfoConf.SUID;
  if (!m_resourceMgr->CreateCfgInstanceFile(instanceFile) || !xbrother::util::FileExist(stdSPConfigOption) ||
      !xbrother::util::FileExist(StdSPDic)) {
    Error("bnorth file not exist!");
    return false;
  }
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpConfigPath = stpRootPath + "/SCHEMECONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpConfigPath);
  std::string strCmd = "cp " + instanceFile + " " + stdSPConfigOption + " " + StdSPDic + " " + ftpConfigPath;
  if (system(strCmd.c_str()) == -1) {
    Error("bnorth GetStdConfig2Ftp error:{}", strCmd);
    return false;
  }

  return true;
}

bool CTCCCenter::SetStdConfigFromFtp() {
  /*auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpConfigPath = stpRootPath + "/SCHEMECONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID + "/";
  std::string instanceFile = ftpConfigPath + m_cfg->commonConf.fileConf.SUConfigInstance;
  std::string stdSPConfigOptionFile = ftpConfigPath + m_cfg->commonConf.fileConf.StdSPConfigOption;
  std::string StdSPDicFile = ftpConfigPath + m_cfg->commonConf.fileConf.StdSPDic;
  std::string strCmd =
      "cp " + instanceFile + " " + stdSPConfigOptionFile + " " + StdSPDicFile + " " + m_cfg->commonConf.BNorthHome;
  if (system(strCmd.c_str()) == -1) {
    Error("bnorth SetStdConfigFromFtp error:{}", strCmd);
    return false;
  }*/
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataPath = stpRootPath + "/SCHEMECONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID;
  std::vector<std::string> files;
  if (!fs::exists(ftpDataPath) || !fs::is_directory(ftpDataPath)) {
    Error("bnorth file path={} not exists.", ftpDataPath);
    return false;
  }

  std::string strFiles;
  for (const auto& entry : fs::directory_iterator(ftpDataPath)) {
    if (fs::is_regular_file(entry.status())) {
      std::string file = "./" + entry.path().filename().string();
      files.push_back(file);
      strFiles += file + ",";
    }
  }
  Info("bnorth set stdconfig success.path = {},file={}", ftpDataPath, strFiles);
  return true;
}
bool CTCCCenter::GetHistoryDataFile() {
  auto strTmpDate = xbrother::util::GetDateFileName();
  auto date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  // auto loacalPath = "/home/xbrother/tmpData/Spot/" + date;
  auto loacalPath = m_storageMgr->GetHistoryDataPath() + "/" + date;
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/TODAYHISDATA/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpDataFile);
  std::string strRm = "rm -f " + ftpDataFile + "*.xml";
  if (std::system(strRm.c_str()) == -1) {
    Error("bnorth GetHistoryDataFile error:{}", strRm);
  }
  std::string strCmd = "cp -rf " + loacalPath + "/* " + ftpDataFile;
  if (system(strCmd.c_str()) == -1) {
    Error("bnorth GetHistoryDataFile error:{}", strCmd);
    return false;
  }
  return true;
}

bool CTCCCenter::GetFactoryConfig(std::vector<std::string>& filesPath) {
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/FACTORYCONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpDataFile);
  std::string localFactoryFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.FactoryConfig;
  std::string strCmd = "cp " + localFactoryFile + " " + ftpDataFile;
  if (system(strCmd.c_str()) == -1) {
    Error("bnorth GetFactoryConfig error:{}", strCmd);
    return false;
  }
  // filesPath.push_back(std::string("/FACTORYCONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/" +
  //                                 m_cfg->commonConf.fileConf.FactoryConfig));
  filesPath.push_back(std::string("./" + m_cfg->commonConf.fileConf.FactoryConfig));

  return true;
}

bool CTCCCenter::SetFactoryConfig(std::vector<std::string>& filesPath) {
  /*auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataPath = stpRootPath + "/FACTORYCONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID + "/";
  std::string ftpDataFile = ftpDataPath + m_cfg->commonConf.fileConf.FactoryConfig;
  xbrother::util::MakePath(ftpDataPath);
  std::string localFactoryFile = m_cfg->commonConf.BNorthHome;
  std::string strCmd = "cp " + ftpDataFile + " " + localFactoryFile;
  if (system(strCmd.c_str()) == -1) {
    Error("bnorth SetFactoryConfig error:{}", strCmd);
    return false;
  }*/
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataPath = stpRootPath + "/FACTORYCONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID;
  std::vector<std::string> files;
  if (!fs::exists(ftpDataPath) || !fs::is_directory(ftpDataPath)) {
    Error("bnorth file path={} not exists.", ftpDataPath);
    return false;
  }

  std::string strFiles;
  for (const auto& entry : fs::directory_iterator(ftpDataPath)) {
    if (fs::is_regular_file(entry.status())) {
      std::string file = "./" + entry.path().filename().string();
      filesPath.push_back(file);
      strFiles += file + ",";
    }
  }
  Info("bnorth set FactoryConfig success.path ={}, file={}", ftpDataPath, strFiles);
  return true;
}

//更新北向配置和系统启动时均会调用
int CTCCCenter::UpdateOption(const XnorthOption& option) {
  Info("bnorth: UpdateOption:\n{}", option.DebugString());
  std::shared_ptr<xbrother::xboard::CTCCClient> clientPtr;
  if (m_clientMgr) {
    clientPtr = m_clientMgr->GetClient(option.id());
    //检查是否有TF卡
#ifndef __x86_64
    if (!clientPtr && "RBC02-PRO" != m_cfg->localInfoConf.hardwareModel && bnorth_util::GetTFCard().empty()) {
      Error("Add bnorth error: neither RBC02-PRO or TF card available!");
      return NORTH_UPD_NO_TF_CARD_ERROR;
    }
#endif
  }

  nlohmann::json optionJson;
  try {
    optionJson = nlohmann::json::parse(option.option());
  } catch (const std::exception& e) {
    Error("bnorth: parse option error:{}", e.what());
    return PARAMS_ERROR;
  };

  auto SU_wsdlNameIt = optionJson.find(CTCCDefine::SU_WSDL);
  //检查是否重复创建
  if (SU_wsdlNameIt != optionJson.end() && clientPtr) {
    //只有在创建时上传SU WSDL文件，如果文件名存在且客户端也存在，则认为冲突
    Error("bnorth: confilct id: ", option.id());
    return NORTH_ALREAD_EXIST;
  }
  auto SC_wsdlNameIt = optionJson.find(CTCCDefine::SC_WSDL);
  auto initMapNameIt = optionJson.find(CTCCDefine::INIT_MAP);
  //在前端页面重复提交时检查文件：如果文件名提示更新了文件，则检查相应文件是否存在
  if (((SU_wsdlNameIt != optionJson.end()) && (*SU_wsdlNameIt != m_cfg->commonConf.serverConf.SUwsdlName))) {
    if (CTCCDefine::DEFAULT_FILE_NAME == *SU_wsdlNameIt) return CONFIG_FILE_NOT_FOUND;
    auto path = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
    if (access(path.c_str(), F_OK) != F_OK) {
      Error("bnorth: SU wsdl file should be uploaded but {} not found", path);
      return CONFIG_FILE_NOT_FOUND;
    }
  }
  if (((SC_wsdlNameIt != optionJson.end()) && (*SC_wsdlNameIt != m_cfg->commonConf.clientConf.SCwsdlName))) {
    if (CTCCDefine::DEFAULT_FILE_NAME == *SC_wsdlNameIt) return CONFIG_FILE_NOT_FOUND;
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
    if (CTCCDefine::DEFAULT_FILE_NAME == *initMapNameIt) return CONFIG_FILE_NOT_FOUND;
    auto path = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
    if (access(path.c_str(), F_OK) != F_OK) {
      Error("bnorth: config mapper file should be uploaded but {} not found", path);
      return CONFIG_FILE_NOT_FOUND;
    }
  }
  if (!UpdateGlobalOption(optionJson)) return CONFIG_ERROR;
  if (!InitModule()) return CONFIG_ERROR;
  if (!m_server->UpdateOption(optionJson)) return CONFIG_ERROR;
  m_storageMgr->UpdateSUID(m_cfg->localInfoConf.SUID);
  optionJson["name"] = option.name();  //提供给Client客户端使用
  if (clientPtr) {
    if (!clientPtr->UpdateOption(optionJson)) return CONFIG_ERROR;
  } else {
    if (!m_clientMgr->AddClient(option.id(), optionJson)) return CONFIG_ERROR;
  }
  return StartPlatformThreads();
}

//在点表变更时被调用
int CTCCCenter::RefreshOption(const XnorthOption& option) { return SUCCESS_X; }

//页面心跳调用
int CTCCCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  auto clientPtr = m_clientMgr->GetClient(option.id());
  if (!clientPtr) {
    Error("bnorth GetOptionStatus: no SUClient ID {}", option.id());
    return PARAMS_ERROR;
  }
  status = CTCCClient::GetStatusDescription(clientPtr->GetClientState());
  return SUCCESS_X;
}

//删除北向配置
int CTCCCenter::DeleteOption(const XnorthOption& option) {
  m_clientMgr->DeleteClient(option.id());
  if (m_clientMgr->Empty()) Release();
  return SUCCESS_X;
}

//系统退出时，停止所有北向并释放资源
int CTCCCenter::FreeNorth() {
  //只需Stop不能Release
  Stop();
  m_clientMgr->StopAlarmThread();
  return SUCCESS_X;
}

bool CTCCCenter::Control(const std::string& resourceID, const std::string& sValue, std::string& errResult) {
  auto res = BPlatform::Control(resourceID, sValue);
  if (res == SUCCESS_X) return true;
  errResult = res == PARAMS_ERROR ? EnmuFailure::CTRL_PARA_ERROR : EnmuFailure::OTHER_ERROR;
  return false;
}

void CTCCCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  auto alarmInfo = ctcc_util::EventInfo2TAlarmInfo(eventInfo, m_cfg->localInfoConf.SUID);
  if (nullptr == alarmInfo) {
    Error("bnorth: unresolvable event ruleID:{},reID={} skip to upload", eventInfo->ruleId, eventInfo->resourceId);
    return;
  }
  switch (eventInfo->state.status) {
    case Status::Born:
      m_alarmMgr->AddActiveAlarm(*eventInfo);
      m_spotCache.SetSpotAlarm(eventInfo->resourceId, eventInfo->level);
      break;
    case Status::Recover:
      m_alarmMgr->DelActiveAlarm(*eventInfo);
      m_spotCache.SetSpotAlarm(eventInfo->resourceId, 0);
      break;
    default:
      Error("bnorth: unresolvable event state={} guid={}, skip to upload", eventInfo->state.status, eventInfo->guid);
      return;
  }

  m_clientMgr->DispatchAlarm(alarmInfo);
}

bool CTCCCenter::InitConfig() {
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/CTCCBNorth/config.json";
#else
      "/xbrother/app/xtemplate/norths/CTCCBNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != F_OK) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return false;
  }
  //应用配置
  m_cfg = std::make_unique<CTCCConf>();
  m_cfg->serverOption = std::make_shared<SoapServerOption>();
  xpack102::json::decode_file(cfgFilePath, *m_cfg);
  //创建临时目录
  std::string cmd = "mkdir -p " + m_cfg->commonConf.BNorthHome + "temp";
  system(cmd.c_str());
  m_cfg->localInfoConf.softwareVersion = util::GetAU02Version();
  m_cfg->localInfoConf.hardwareModel = util::GetHardwareModel();
  Info("Client Message Type:{},Server Message Type:{}, password:{}, verifyTimestamp:{}, verifySign:{}, Message Desc:{}",
       m_cfg->messageType.clientType, m_cfg->messageType.serverType, m_cfg->messageType.password,
       m_cfg->messageType.verifyTimestamp, m_cfg->messageType.verifySign, m_cfg->messageType.desc);
  return true;
}

//初始化资源
//初始化耗时操作
//在服务真正被启用时调用，以开启业务
bool CTCCCenter::InitModule() {
  if (initialized) return true;

  auto suWsdlPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
  auto ftpCfgPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.ftpConfig;
  auto initMapPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
  auto stdOptionFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;

  m_server = std::make_unique<CTCCServer>(m_cfg->commonConf.serverConf.processThreadNum, suWsdlPath);
  m_ftpServerMgr = std::make_unique<BFtpServerMgr>(ftpCfgPath);

  m_context.server = m_server.get();
  m_context.ftpServerMgr = m_ftpServerMgr.get();

  //注意初始化顺序和可能的失败
  m_storageMgr->Init(m_cfg->localInfoConf.SUID);
  m_ftpServerMgr->Init();
  m_ftpServerMgr->CreateDefaultPath(m_cfg->localInfoConf.SUID);
  m_clientMgr->Init(&m_context);
  m_server->Init(&m_context);

  //初始化时如果为空，则加载一次资源表
  // TODO:资源表解析失败时的容错
  if (m_resourceMgr->Empty() && !m_resourceMgr->LoadCSVResource(initMapPath)) {
    return false;
  }
  if (!m_resourceMgr->LoadStdOptionFile(stdOptionFile)) return false;

  initialized = true;

  return true;
}

bool CTCCCenter::Stop() {
  m_server->Stop();
  m_dacMgr->Stop();
  //全部交由m_context清理
  m_context.Clear();

  StopPlatformThreads();

  return true;
}

//所有北向被删除时,释放资源,不再使用
int CTCCCenter::Release() {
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
bool CTCCCenter::UpdateGlobalOption(const nlohmann::json& optionJson) {
  auto SU_IPIt = optionJson.find(CTCCDefine::SU_IP);
  auto SU_IDIt = optionJson.find(CTCCDefine::SU_ID);
  auto hardwareVersionIt = optionJson.find(CTCCDefine::HARDWARE_VERSION);
  if (SU_IPIt == optionJson.end() || SU_IDIt == optionJson.end() || hardwareVersionIt == optionJson.end()) {
    return false;
  }
  m_cfg->localInfoConf.SUID = *SU_IDIt;
  m_cfg->localInfoConf.SUIP = *SU_IPIt;
  m_cfg->localInfoConf.hardwareVersion = *hardwareVersionIt;
  return true;
}

}  // namespace xboard
}  // namespace xbrother