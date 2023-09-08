#include "CTCC_api_helper.h"

#include "CTCC_context.h"

namespace xbrother {
namespace xboard {

void CTCCApiHelper::Init(CTCCContext* context) {
  m_context = context;
  m_baseHepler.Init(&context->cfg->commonConf);
}

/*拓展接口,url各参数代表的功能:
服务创建前可被调用的接口:
clientList:客户端列表参数
check:校验
loadFile:北向APP在保存配置前通知插件更新文件,并将配置写回
dynamicDefault:动态默认参数
服务创建后才被调用的接口:
dynamicOption:北向APP获取插件的动态参数,并将配置写回
debug:调试连接发包
*/
int CTCCApiHelper::HandleAdvanceAPI(const XnorthOption& option, const std::string& url, const std::string& params,
                                    std::string& result) {
  if (nullptr == m_context) return m_baseHepler.HandleBaseAPI(option, url, params, result);

  if (url == "clientList") {
    GetClientOptions(result);
    return SUCCESS_X;
  } else if (url == "check") {
    //只检查映射表
    if (params == m_context->cfg->commonConf.fileConf.initMap) {
      if (!m_context->resourceMgr->CheckCSVResource(
              m_context->cfg->commonConf.BNorthHome + "temp/" + m_context->cfg->commonConf.fileConf.initMap, result))
        return FORMAT_ERROR;
    }
    return SUCCESS_X;
  } else if (url == "dynamicOption") {
    //动态渲染(连接信息)参数,只需要知道成功还是失败即可
    return SetDynamicOption(option, result) ? SUCCESS_X : UNKNOW_ERROR;
  } else if (url == "dynamicDefault") {
    //动态默认参数,只需要知道成功还是失败即可
    nlohmann::json optionJson;
    if (GetGlobalOption(optionJson)) {
      result = optionJson.dump();
      return SUCCESS_X;
    }
    return UNKNOW_ERROR;
  } else if (url == "debug") {
    if (option.id().empty()) return PARAMS_ERROR;
    auto clientPtr = m_context->clientMgr->GetClient(option.id());
    if (!clientPtr) return PARAMS_ERROR;
    if (clientPtr->CommandLog(params, result))
      BApiHelper::AdvancedSuccess(result);
    else
      BApiHelper::AdvancedError(result);
    return SUCCESS_X;
  } else if (url == "loadFile") {
    return CheckUploadedFile(option, result) ? SUCCESS_X : UNKNOW_ERROR;
  }
  return m_baseHepler.HandleBaseAPI(option, url, params, result);
}

//有更新就返回true
// SU信息,每个AU02都不一样,但同一个B接口的所有连接都是相同的
//用于动态渲染参数
bool CTCCApiHelper::GetFixedOption(nlohmann::json& optionJson) {
  auto hardwareModelIt = optionJson.find(CTCCDefine::HARDWARE_MODEL);
  auto softwareVersionIt = optionJson.find(CTCCDefine::SOFTWARE_VERSION);

  if (hardwareModelIt == optionJson.end() || softwareVersionIt == optionJson.end() ||
      std::string(*hardwareModelIt) != m_context->cfg->localInfoConf.hardwareModel ||
      std::string(*softwareVersionIt) != m_context->cfg->localInfoConf.softwareVersion) {
    optionJson[CTCCDefine::HARDWARE_MODEL] = m_context->cfg->localInfoConf.hardwareModel;
    optionJson[CTCCDefine::SOFTWARE_VERSION] = m_context->cfg->localInfoConf.softwareVersion;
    return true;
  }
  return false;
}

//有更新就返回true
//虽然每个连接都可以独立配置,但实际上是全局配置的信息
//用于动态渲染参数和默认参数
bool CTCCApiHelper::GetGlobalOption(nlohmann::json& optionJson) {
  auto SU_IPIt = optionJson.find(CTCCDefine::SU_IP);
  auto SU_IDIt = optionJson.find(CTCCDefine::SU_ID);

  auto HARDWARE_VERSIONIt = optionJson.find(CTCCDefine::HARDWARE_VERSION);

  auto SU_PORTIt = optionJson.find(CTCCDefine::SU_PORT);
  auto SU_ADDRESSIt = optionJson.find(CTCCDefine::SU_ADDRESS);

  if (SU_IPIt == optionJson.end() || SU_IDIt == optionJson.end() || HARDWARE_VERSIONIt == optionJson.end() ||
      SU_PORTIt == optionJson.end() || SU_ADDRESSIt == optionJson.end() ||
      std::string(*SU_IPIt) != m_context->cfg->localInfoConf.SUIP ||
      std::string(*SU_IDIt) != m_context->cfg->localInfoConf.SUID ||
      std::string(*HARDWARE_VERSIONIt) != m_context->cfg->localInfoConf.hardwareVersion ||
      std::string(*SU_PORTIt) != m_context->cfg->serverOption->port ||
      std::string(*SU_ADDRESSIt) != m_context->cfg->serverOption->address) {
    optionJson[CTCCDefine::SU_IP] = m_context->cfg->localInfoConf.SUIP;
    optionJson[CTCCDefine::SU_ID] = m_context->cfg->localInfoConf.SUID;

    optionJson[CTCCDefine::HARDWARE_VERSION] = m_context->cfg->localInfoConf.hardwareVersion;

    optionJson[CTCCDefine::SU_PORT] = m_context->cfg->serverOption->port;
    optionJson[CTCCDefine::SU_ADDRESS] = m_context->cfg->serverOption->address;
    return true;
  }
  return false;
}

//设置动态参数
bool CTCCApiHelper::SetDynamicOption(const XnorthOption& northOption, std::string& result) {
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  bool updateFlag = m_context->clientMgr->GetClientOption(northOption.id(), optionJson);
  if (GetFixedOption(optionJson)) updateFlag = true;
  if (GetGlobalOption(optionJson)) updateFlag = true;
  if (m_context->ftpServerMgr->GetOption(optionJson)) updateFlag = true;

  //可能被SC修改的信息
  if (m_context->server->GetOption(optionJson)) updateFlag = true;
  if (updateFlag) {
    XnorthOption northOptionCopy;
    northOptionCopy.CopyFrom(northOption);
    northOptionCopy.set_option(optionJson.dump());
    result = northOptionCopy.SerializeAsString();
    return true;
  }
  return false;
}

//一次性检查临时区域的所有文件,有更新的就移动
bool CTCCApiHelper::CheckUploadedFile(const XnorthOption& northOption, std::string& result) {
  bool loadFlag = false;
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
  //由于连接信息并不会显示文件名称,失败时直接将文件改成默认名称即可
  // SC WSDL文件先不管,防止id冲突时文件放错目录
  auto SU_wsdlNameIt = optionJson.find(CTCCDefine::SU_WSDL);
  auto initMapNameIt = optionJson.find(CTCCDefine::INIT_MAP);
  if (SU_wsdlNameIt != optionJson.end() && !SU_wsdlNameIt->empty()) {
    const std::string& fileName = m_context->cfg->commonConf.serverConf.SUwsdlName;
    if (m_baseHepler.CheckUploadedFile(*SU_wsdlNameIt, fileName, CTCCDefine::DEFAULT_FILE_NAME)) {
      loadFlag = true;
      optionJson[CTCCDefine::SU_WSDL] = fileName;
    }
  }

  if (initMapNameIt != optionJson.end() && !initMapNameIt->empty()) {
    const std::string& fileName = m_context->cfg->commonConf.fileConf.initMap;
    if (m_baseHepler.CheckUploadedFile(*initMapNameIt, fileName, CTCCDefine::DEFAULT_FILE_NAME)) {
      loadFlag = true;
      optionJson[CTCCDefine::INIT_MAP] = fileName;
      //立即加载资源表
      if (!m_context->resourceMgr->LoadCSVResource(m_context->cfg->commonConf.BNorthHome + fileName)) return false;
    }
  }

  if (loadFlag) {
    XnorthOption cvtOption;
    cvtOption.CopyFrom(northOption);
    cvtOption.set_option(optionJson.dump());
    result = cvtOption.SerializeAsString();
  }
  return true;
}

//获取客户端配置列表信息，需要的字段详见columnSchema.json
void CTCCApiHelper::GetClientOptions(std::string& result) {
  nlohmann::json resultJson = BApiHelper::GetSuccessMsg();
  auto& arrayJson = resultJson["clientList"] = nlohmann::json::array();
  if (m_context->clientMgr) {
    for (auto& [clientID, clientPtr] : m_context->clientMgr->GetAllClients()) {
      nlohmann::json clientConfig{{"id", clientID}};
      auto& optionJson = clientConfig["option"];
      clientPtr->GetOption(optionJson, false);
      optionJson["name"] = clientPtr->GetName();
      optionJson["status"] = CTCCClient::GetStatusDescription(clientPtr->GetClientState());

      optionJson[CTCCDefine::SU_ID] = m_context->cfg->localInfoConf.SUID;
      optionJson[CTCCDefine::MANUFACTURER] = m_context->cfg->localInfoConf.manufacturer;
      optionJson[CTCCDefine::HARDWARE_MODEL] = m_context->cfg->localInfoConf.hardwareModel;
      arrayJson.emplace_back(clientConfig);
    }
  }
  result = resultJson.dump();
}

}  // namespace xboard
}  // namespace xbrother
