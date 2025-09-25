#include "internal/app/north/north_app.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "configs/config_json.h"
#include "internal/app/north/north_blob_pusher.h"
#include "internal/app/north/north_datatransit_impl.h"
#include "internal/app/north/north_option_db_helper.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/util/valuetrans.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/md5/md5.h"

namespace xbrother {
namespace xboard {

NorthApp* NorthApp::g_pNorthApp = new NorthApp;

NorthApp::NorthApp()
    : isStarted(false),
      processApp_(nullptr),
      collectApp_(nullptr),
      tsdbApp_(nullptr),
      m_eventApp(nullptr),
      valueQueueCount_(0),
      eventQueueCount_(0) {}

NorthApp::~NorthApp() {}

NorthApp* NorthApp::GetInstance() { return g_pNorthApp; }

int NorthApp::Init(IAppContext* context) {
  int ret = 0;
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  //根据环境配置组合生成north服务配置
  AppManager* appmgr = dynamic_cast<AppManager*>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf* appConf = appmgr->GetAppConfByName("north");
  if (!appConf) {
    Error("GetAppConfByName north return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<NorthConf>(appConf->conf, north_json, cfg_);

  //获取上游的处理器
  auto app = appmgr->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  processApp_ = dynamic_cast<IBroker*>(app.get());
  if (processApp_ == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //获取上游的采集业务
  app = appmgr->GetAppByName("collect");
  if (app == nullptr) {
    Error("GetAppByName collect failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  collectApp_ = dynamic_cast<ISouthPlatform*>(app.get());
  if (collectApp_ == nullptr) {
    Error("dynamic_cast ISouthPlatform failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //获取同级的时序存储业务
  app = appmgr->GetAppByName("tsdb");
  if (app == nullptr) {
    Error("GetAppByName tsdb failed:{}, skip it", getErrMsg(APP_START_ERROR));
  } else {
    tsdbApp_ = dynamic_cast<ITsdb*>(app.get());
    if (tsdbApp_ == nullptr) {
      Error("dynamic_cast ITsdb failed:{}, skip it", getErrMsg(APP_START_ERROR));
    }
  }

  //获取告警模块app
  //获取同级的时序存储业务
  app = appmgr->GetAppByName("event");
  if (app == nullptr) {
    Error("GetAppByName event failed:{}, skip it", getErrMsg(APP_START_ERROR));
  } else {
    m_eventApp = dynamic_cast<EventApp*>(app.get());
    if (m_eventApp == nullptr) {
      Error("dynamic_cast event failed:{}, skip it", getErrMsg(APP_START_ERROR));
    }
  }

  //初始化北向代理插件管理器
  pluginMgr_ = std::make_shared<NorthPluginManager>();
  if (!pluginMgr_ ||
      SUCCESS_X != (ret = pluginMgr_->Init(cfg_->plugin_manager.norths, cfg_->plugin_manager.protocol_path,
                                           cfg_->plugin_manager.plugin_path))) {
    Error("north plugin manager init failed:{}", getErrMsg(ret));
    return PLUGIN_INIT_ERROR;
  }
  Info("north plugin manager init success");

  //初始化北向选项数据库管理器
  if (SUCCESS_X != (ret = NorthOptionDBHelper::GetInstance()->Init(&cfg_->optionDB))) {
    Error("north option db helper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("north option db helper init success");

  return SUCCESS_X;
}

int NorthApp::Start() {
  int ret = 0;
  if (!isStarted) {
    //创建所有的北向代理，启动北向连接
    ret = createNorths();
    if (ret != SUCCESS_X) {
      Error("createNorths failed");
      return ret;
    }

    Info("north app started success");
    isStarted = true;
  }

  return SUCCESS_X;
}

int NorthApp::Stop() {
  if (isStarted) {
    //释放掉所有的北向代理
    int ret = destroyNorths();
    if (ret != SUCCESS_X) {
      Error("destroyNorths failed");
      return ret;
    }

    Info("north app stopped success");
    isStarted = false;
  }

  return SUCCESS_X;
}

std::string NorthApp::GetName() { return "north"; }

std::string NorthApp::GetVersion() { return "0.0.1"; }

int NorthApp::SubscribeValue(std::shared_ptr<IQueue>& queue) {
  //队列名north.value.XX，其中XX为自增数字
  QueueConf conf = cfg_->subscribe.valueQueue;
  conf.queue = conf.queue + "." + std::to_string(++valueQueueCount_);

  //订阅上游处理器的测点队列
  int ret = processApp_->Subscribe(&conf, queue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", conf.queue, getErrMsg(ret));
  }

  return ret;
}

void NorthApp::UnSubscribeValue(const std::shared_ptr<IQueue>& queue) {
  //退订上游处理器的测点队列
  processApp_->UnSubscribe(queue);
}

int NorthApp::SubscribeEvent(std::shared_ptr<IQueue>& queue) {
  //队列名north.value.XX，其中XX为自增数字
  QueueConf conf = cfg_->subscribe.eventQueue;
  conf.queue = conf.queue + "." + std::to_string(++eventQueueCount_);

  //订阅上游处理器的事件队列
  int ret = processApp_->Subscribe(&conf, queue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", conf.queue, getErrMsg(ret));
  }

  return ret;
}

void NorthApp::UnSubscribeEvent(const std::shared_ptr<IQueue>& queue) {
  //退订上游处理器的事件队列
  processApp_->UnSubscribe(queue);
}

int NorthApp::GetSnapValue(const ResourceIDs* request, PullValueResp* response) {
  //构造参数
  int size = request->resource_id_size();
  std::vector<std::string> ids(size);
  for (int i = 0; i < size; ++i) {
    ids[i] = request->resource_id(i);
  }

  //调用接口
  std::vector<SpotValue> svs;
  int ret = GetSnapValue(ids, svs);
  if (ret != SUCCESS_X) {
    Error("GetSnapValue failed:{}", getErrMsg(ret));
    return ret;
  }

  //构造返回结果
  for (auto& value : svs) {
    SpotValue_Agent2Proto(value, response->add_spots());
  }

  return SUCCESS_X;
}

int NorthApp::GetSnapValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values) {
  return collectApp_->PullValue(ids, values);
}

int NorthApp::GetHistoryValue(const GetHistoryValueReq* request, GetHistoryValueResp* response) {
  //构造参数
  int size = request->resource_id_size();
  std::vector<std::string> ids(size);
  for (int i = 0; i < size; ++i) {
    ids[i] = request->resource_id(i);
  }

  //调用接口
  std::unordered_map<std::string, std::vector<SpotValue>> res2values;
  int ret = GetHistoryValue(ids, request->begin(), request->end(), res2values);
  if (ret != SUCCESS_X) {
    Error("GetHistoryValue failed:{}", getErrMsg(ret));
    return ret;
  }

  //构造返回结果
  auto m = response->mutable_res2values();
  for (auto& pr : res2values) {
    PullValueResp res;
    for (auto& v : pr.second) {
      internal::pkg::proto::common::SpotValue* spot = res.add_spots();
      SpotValue_Agent2Proto(v, spot);
    }
    (*m)[pr.first] = res;
  }
  return SUCCESS_X;
}

int NorthApp::GetHistoryValue(std::vector<std::string>& ids, uint64_t begin, uint64_t end,
                              std::unordered_map<std::string, std::vector<SpotValue>>& res2values) {
  if (tsdbApp_) return tsdbApp_->GetHistoryData(ids, begin, end, res2values);
  return APP_START_ERROR;
}

int NorthApp::Control(const PostControlReq* request, Empty* response) {
  //调用接口
  int ret = Control(request->resource_id(), request->value());
  if (ret != SUCCESS_X) {
    Error("Control failed:{}", getErrMsg(ret));
    return ret;
  }

  return SUCCESS_X;
}

//推送日志打印开关
int NorthApp::DebugPrint(const DebugParams* request, Empty* response) {
  XnorthOption xnorthOption;
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    for (auto& it : idToNorthOption_) {
      if (it.second.protocol() == "mqtt" || it.second.protocol() == "nats") {
        xnorthOption = it.second;
        break;
      }
    }
  }
  NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(xnorthOption.protocol());
  if (conf == nullptr) {
    Error("GetNorthorConfByProtocolName protocol:{} failed", xnorthOption.protocol());
    return NOT_EXIST_ERROR;
  }

  std::shared_ptr<Northor> northor = findNorthByName(conf->name);
  if (northor) {
    std::string params = request->params();
    return northor->DebugConnectionNorth(xnorthOption, params);
  }

  return NOT_EXIST_ERROR;
}

//拓展接口，所有新增接口由此分发
//参数protocol:用于查找对应北向，允许并优先使用northName，否则视为protocol
// id:XnorthOptionID，action:url，option:params
// PS:不传入XnorthOption参数，尽量使用request->option()作为参数；TODO：同时传入XnorthOption
int NorthApp::AdvancedRPC(const CommonReqMsg* request, CommonMsg* response) {
  std::string result;
  int ret = 0;
  if (std::shared_ptr<Northor> northor = findNorthByName(request->protocol())) {
    ret = northor->AdvanceRPCNorth(XnorthOption(), request->action(), request->option(), result);
  } else {
    std::string northorName;
    ret = advancedRPC(request, northorName, result);
  }
  if (ret != SUCCESS_X) return ret;
  response->set_data(result);
  return ret;
}

int NorthApp::Control(const std::string& spot_id, const std::string& value) {
  return collectApp_->Control(spot_id, value);
}

int NorthApp::GetProgressMsg(const CommonReqMsg* request, ProgressMsg* response) {
  std::string northorName, result;
  int ret = advancedRPC(request, northorName, result);
  if (ret != SUCCESS_X) return ret;
  if (!response->ParseFromString(result)) return FORMAT_ERROR;
  return SUCCESS_X;
}

//文件服务
// import导入：给出(临时)文件位置
// check:给出校验结果
// export导出:给出文件位置
int NorthApp::FileService(const CommonReqMsg* request, CommonMsg* response) {
  std::string northorName, result;
  int ret = advancedRPC(request, northorName, result);
  response->set_data(result);
  if (ret != SUCCESS_X) return ret;
  if (ret == SUCCESS_X) {
    std::lock_guard<std::shared_mutex> locker(northorDirtyLock_);
    northorDirty_[northorName] = true;
  }
  return ret;
}

int NorthApp::EventConfir(const std::string& eventID, const string& type) {
  Info("NorthApp::EventConfir:{},{}", eventID, type);
  // TODO
  return SUCCESS_X;
}

IBlobPusher* NorthApp::BlobPusherCreate() {
  std::shared_lock<std::shared_mutex> lock(blobPusherLock_);
  auto bp = new NorthBlobPusher(this);
  listBlobPusher_.push_back(bp);
  Info("NorthApp BlobPusherCreate");
  return bp;
}
int NorthApp::BlobPusherDestory(IBlobPusher* bp) {
  std::shared_lock<std::shared_mutex> lock(blobPusherLock_);
  auto iter = listBlobPusher_.begin();
  for (; iter != listBlobPusher_.end(); iter++) {
    if (*iter = bp) {
      listBlobPusher_.erase(iter);
      break;
    }
  }

  delete bp;

  Info("NorthApp BlobPusherDestory");
  return 0;
}

int NorthApp::AdvanceRPCSouth(const std::string& requestJsonStr, std::string& response) {
  // Info("{} called", __FUNCTION__);
  nlohmann::json requestJson;
  try {
    requestJson = nlohmann::json::parse(requestJsonStr);
  } catch (const std::exception& e) {
    Error("{} called with params {} failed, error: {}", __FUNCTION__, requestJsonStr, e.what());
    return PARAMS_ERROR;
  };
  auto paramIt = requestJson.find("param");
  if (paramIt == requestJson.end()) {
    //正常编码则不会发生
    Error("key: param not found when {} called", __FUNCTION__);
    return PARAMS_ERROR;
  }
  std::string param = *paramIt;
  // url判断
  if (param == "northApp") {
    //本层执行
  } else {
    if (m_eventApp == nullptr)
      return collectApp_->AdvanceRPCSouth(requestJsonStr, response);
    else
      return m_eventApp->AdvanceRPCSouth(requestJsonStr, response);
  }
  return FUNCTION_NOT_EXIST_ERROR;
}

int NorthApp::AdvanceRPCNorth(const std::string& requestJson, std::string& response) {
  return FUNCTION_NOT_EXIST_ERROR;
}

int NorthApp::Open(BlobInfo& info) {
  bool hasNats = false;
  std::list<XnorthOption> listOptions;
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    for (auto& it : idToNorthOption_) {
      listOptions.push_back(it.second);
      NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(it.second.protocol());
      if (conf != nullptr) {
        if (conf->name == "nats") {
          hasNats = true;
        }
      }
    }
  }

  string url = "open";

  string param = "Key=" + info.Key + "&Mime=" + info.Mime + "&pParam=" + info.prvParam;

  string result = "";
  for (auto& it : listOptions) {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(it.protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed", it.protocol());
      continue;
    }
    if (conf->name != "MqttNorth" && conf->name != "nats") {
      continue;
    }
    if (hasNats && conf->name != "nats") {
      continue;
    }
    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    if (northor) {
      result = "";
      int rc = northor->AdvanceRPCNorth(it, url, param, result);
      if (rc != 0) {
        Error("Open north option id:{} of northor:{} result{} error code:{}", it.id(), conf->name, result.c_str(), rc);
        return rc;
      }
    }
  }
  if (listOptions.size() == 0) {
    Info("NorthApp Open failed,no northOptions  key:{} mime:{}", info.Key, info.Mime);
    return NOT_EXIST_ERROR;
  }
  Info("NorthApp Open success, key:{} mime:{}", info.Key, info.Mime);
  return SUCCESS_X;
}

int NorthApp::Write(BlobInfo& info, void* buf, int len) {
  bool hasNats = false;
  std::list<XnorthOption> listOptions;
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    for (auto& it : idToNorthOption_) {
      listOptions.push_back(it.second);
      NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(it.second.protocol());
      if (conf != nullptr) {
        if (conf->name == "nats") {
          hasNats = true;
        }
      }
    }
  }

  string url = "write?Key=" + info.Key + "&Mime=" + info.Mime + "&pParam=" + info.prvParam;

  string param = string((char*)buf, len);
  for (auto& it : listOptions) {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(it.protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed", it.protocol());
      continue;
    }
    if (conf->name != "MqttNorth" && conf->name != "nats") {
      continue;
    }
    if (hasNats && conf->name != "nats") {
      continue;
    }
    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    if (northor) {
      string result = "";
      int rc = northor->AdvanceRPCNorth(it, url, param, result);
      if (rc != 0) {
        Info("Close north option id:{} of northor:{} result{} error code:{}", it.id(), conf->name, result.c_str(), rc);
        return rc;
      }
    }
  }
  Info("NorthApp Write success, key:{} mime:{}", info.Key, info.Mime);
  return SUCCESS_X;
}

int NorthApp::Close(BlobInfo& info) {
  std::list<XnorthOption> listOptions;
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    for (auto& it : idToNorthOption_) {
      listOptions.push_back(it.second);
    }
  }
  string url = "close";

  string param = "Key=" + info.Key + "&Mime=" + info.Mime + "&pParam=" + info.prvParam;
  ;

  for (auto& it : listOptions) {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(it.protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed", it.protocol());
      continue;
    }
    if (conf->name != "MqttNorth" && conf->name != "nats") {
      continue;
    }

    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    if (northor) {
      string result = "";
      int rc = northor->AdvanceRPCNorth(it, url, param, result);
      if (rc != 0) {
        Info("Close north option id:{} of northor:{} result{} error code:{}", it.id(), conf->name, result.c_str(), rc);
        return rc;
      }
    }
  }
  Info("NorthApp Close success, key:{} mime:{}", info.Key, info.Mime);
  return SUCCESS_X;
}

int NorthApp::GetXnorthList(const XnorthName* request, XnorthConfigList* response) {
  auto northOptionList = getNorthOptionsByNorthName(request->name());
  for (const auto& northOption : northOptionList) {
    XnorthConfig* config = response->add_configs();
    config->set_id(northOption.id());
    config->set_name("-");
    config->set_template_uri("xbroker/xnorth/xnorth_xbt");
    config->mutable_payload()->CopyFrom(northOption);

    if (config->payload().protocol() == "mqtt") {
      std::string target = config->payload().target();
      if (target.find(":") == std::string::npos) {
        target += ":6700";
        config->mutable_payload()->set_target(target);
      }
    }
  }

  return SUCCESS_X;
}

int NorthApp::PostXnorth(const XnorthConfig* request, XnorthConfig* response) {
  //根据协议类型找到北向代理配置
  int ret = 0;
  NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(request->payload().protocol());
  if (conf == nullptr) {
    Error("GetNorthorConfByProtocolName protocol:{} failed:{}", request->payload().protocol(), getErrMsg(ret));
    return PARAMS_ERROR;
  }

  if (!request->payload().id().empty()) {
    response->set_id(request->payload().id());
  } else {
    //北向名称+页面上的名称+北向地址（ps: target可以为空
    auto md5Str = conf->name + request->payload().name() + request->payload().target();
    response->set_id(MD5(md5Str).toStr());
  }

  response->set_name(request->name());
  response->set_template_uri(request->template_uri());

  response->mutable_payload()->CopyFrom(request->payload());

  if (response->payload().guid().empty()) {
    response->mutable_payload()->set_guid(response->id());
    response->mutable_payload()->set_id(response->id());
  }

  if (response->payload().protocol() == "mqtt") {
    std::string target = response->payload().target();
    if (target.find(":") == std::string::npos) {
      target += ":6700";
      response->mutable_payload()->set_target(target);
    }
    response->mutable_payload()->set_id(response->id());
  }

  //如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
  std::shared_ptr<Northor> northor = findNorthByName(conf->name);
  if (northor == nullptr) {
    //初始化北向代理
    ret = initNorth(northor, conf);
    if (ret != SUCCESS_X) {
      Error("init northor name:{} failed:{}", conf->name, getErrMsg(ret));
      return ret;
    }
    Info("init northor name:{} success", conf->name);

    //管理北向代理
    setNorthByName(conf->name, northor);
  }
  // update前让北向检查是否需要更新option
  {
    std::lock_guard<std::shared_mutex> lock(northorDirtyLock_);
    auto northDirtyIt = northorDirty_.find(conf->name);
    if (northDirtyIt != northorDirty_.end() && northDirtyIt->second) {
      std::string optionResult = "";
      if (northor->AdvanceRPCNorth(response->payload(), "loadFile", "update", optionResult) == SUCCESS_X &&
          !optionResult.empty()) {
        XnorthOption northOption;
        if (northOption.ParseFromString(optionResult)) {
          response->mutable_payload()->CopyFrom(std::move(northOption));
        }
      }
    }
    northorDirty_.clear();
  }

  //北向代理添加代理选项并自动启动推送
  ret = northor->UpdateOption(response->payload());
  if (ret != SUCCESS_X) {
    Error("update north option id:{} of northor:{} failed:{}", response->id(), conf->name, getErrMsg(ret));
    return ret;
  }
  Info("update north option id:{} of northor:{} success", response->id(), conf->name);

  //存储代理选项
  if (response->payload().protocol() != "nats") {
    if (NorthOptionDBHelper::GetInstance()->GetOptionDB2() != nullptr) {
      ret = NorthOptionDBHelper::GetInstance()->GetOptionDB2()->UpdateOption(response->id(), response->payload());
    } else {
      ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(response->id(), response->payload());
    }
    {
      std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
      idToNorthOption_[response->id()] = response->payload();
    }
  } else {
    ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(response->id(), response->payload());
    {
      std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
      idToNorthOption_[response->id()] = response->payload();
    }
  }
  
  if (ret != SUCCESS_X) {
    Error("update north option id:{} to optionDB failed:{}", response->id(), getErrMsg(ret));
    return ret;
  }
  Info("update north option id:{} to optionDB success", response->id());

  //返回结果
  return SUCCESS_X;
}

int NorthApp::DelXnorth(const XnorthConfig* request, Empty* response) {
  XnorthOption xnorthOption;
  //返回结果
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    auto iter = idToNorthOption_.find(request->id());
    if (iter == idToNorthOption_.end()) {
      Error("Not find Option by ID:{}", request->id().c_str());
      return PARAMS_ERROR;
    }
    xnorthOption = iter->second;
  }

  //清理代理选项
  int ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->DeleteOption(request->id());
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    idToNorthOption_.erase(request->id());
  }
  if (ret != SUCCESS_X) {
    Error("delete north option id:{} from optionDB failed:{}", request->id(), getErrMsg(ret));
    //      return ret;
  } else {
    Info("delete north option id:{} from optionDB success", request->id());
  }

  NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(xnorthOption.protocol());
  if (conf == nullptr) {
    Error("GetNorthorConfByProtocolName protocol:{} failed:{}", xnorthOption.protocol(), getErrMsg(ret));
    return SUCCESS_X;
  }

  std::shared_ptr<Northor> northor = findNorthByName(conf->name);
  if (northor) {
    //北向代理删除代理选项并停止推送
    ret = northor->DeleteOption(xnorthOption);
    if (ret != SUCCESS_X) {
      Error("delete north option id:{} of northor:{} failed:{}", request->id(), conf->name, getErrMsg(ret));
      //      return ret;
    }
    Info("delete north option id:{} of northor:{} success", request->id(), conf->name);
  }
  return SUCCESS_X;
}

int NorthApp::PostXnorthStatus(const PostXnorthStatusReq* request, Empty* response) {
  //根据协议类型找到北向代理配置
  int ret = 0;
  NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(request->payload().protocol());
  if (conf == nullptr) {
    Error("GetNorthorConfByProtocolName protocol:{} failed:{}", request->payload().protocol(), getErrMsg(ret));
    return PARAMS_ERROR;
  }

  std::shared_ptr<Northor> northor = findNorthByName(conf->name);

  // payload中可能没有完整信息
  const auto& itOption = idToNorthOption_.find(request->payload().id());
  if (!northor || itOption == idToNorthOption_.end()) {
    Error("PostXnorthStatus can not found north option with id:{} !", request->payload().id());
    return PARAMS_ERROR;
  }

  auto& _northOption = itOption->second;
  if (request->enable()) {
    //启用北向连接
    ret = northor->StartOption(_northOption);
    if (ret != SUCCESS_X) {
      Error("start north option id:{} of northor:{} failed:{}", request->payload().id(), conf->name, getErrMsg(ret));
      return ret;
    }
    Info("start north option id:{} of northor:{} success", request->payload().id(), conf->name);
  } else {
    //暂停北向连接
    ret = northor->StopOption(_northOption);
    if (ret != SUCCESS_X) {
      Error("stop north option id:{} of northor:{} failed:{}", request->payload().id(), conf->name, getErrMsg(ret));
      return ret;
    }
    Info("stop north option id:{} of northor:{} success", request->payload().id(), conf->name);
  }
  _northOption.set_enable(request->enable());
  //客户端类型的北向，如mqtt，原本配置中没有enable选项，理论上不影响22-11-15
  //成功后，存储北向状态
  ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(request->payload().id(), _northOption);
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    idToNorthOption_[request->payload().id()] = _northOption;
  }
  if (ret != SUCCESS_X) {
    Error("update north option id:{} to optionDB failed:{}", request->payload().id(), getErrMsg(ret));
    return ret;
  }
  return SUCCESS_X;
}

int NorthApp::GetXnorthInfo(const XnorthConfig* request, XnorthConfig* response) {
  std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
  auto optionIt = idToNorthOption_.find(request->id());
  if (optionIt != idToNorthOption_.end()) {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(optionIt->second.protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed", optionIt->second.protocol());
      return UNKNOW_ERROR;
    }
    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    if (northor) {
      std::string optionResult = "";
      if (northor->AdvanceRPCNorth(optionIt->second, "dynamicOption", "get", optionResult) == SUCCESS_X &&
          !optionResult.empty()) {
        XnorthOption northOption;
        if (northOption.ParseFromString(optionResult)) {
          optionIt->second.CopyFrom(std::move(northOption));
          NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(optionIt->first, optionIt->second);
        }
      }
    }
    response->set_id(optionIt->first);
    response->set_name("-");
    response->set_template_uri("xbroker/xnorth/xnorth_xbt");
    response->mutable_payload()->CopyFrom(optionIt->second);
    return SUCCESS_X;
  }
  Error("Not find Option by ID:{}", request->id().c_str());
  return PARAMS_ERROR;
}

int NorthApp::GetXnorthStatus(const XnorthConfig* request, XnorthStatus* response) {
  //对服务端类型的也可以直接使用XnorthOption中的enable字段，保持与其他北向的一致性，暂时不使用
  XnorthOption xnorthOption;
  //返回结果
  bool isFind = false;
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    for (auto& it : idToNorthOption_) {
      if (it.first == request->id()) {
        xnorthOption = it.second;
        isFind = true;
        break;
      }
    }
  }

  if (!isFind) {
    Error("Not find Option by ID:{}", request->id().c_str());
    return PARAMS_ERROR;
  }

  NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(xnorthOption.protocol());
  if (conf == nullptr) {
    Error("GetNorthorConfByProtocolName protocol:{} failed", xnorthOption.protocol());
    return SUCCESS_X;
  }

  std::shared_ptr<Northor> northor = findNorthByName(conf->name);
  if (northor) {
    //北向代理查询状态
    std::string status = "";
    northor->GetOptionStatus(xnorthOption, status);
    Info("Get north option id:{} of northor:{} status{} success", request->id(), conf->name, status.c_str());
    response->set_status(status);
  }
  return SUCCESS_X;
}

int NorthApp::PostXnorthRefresh(const XnorthID* request, Empty* response) {
  std::vector<XnorthOption> northOpts;
  //返回结果
  {
    std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
    for (auto& it : idToNorthOption_) {
      if (request != NULL) {
        if (it.first == request->id()) {
          northOpts.push_back(it.second);
          break;
        }
      } else {
        northOpts.push_back(it.second);
      }
    }
  }

  if (northOpts.empty()) {
    if (request != NULL) {
      Error("Not find Option by ID:{}", request->id().c_str());
      return PARAMS_ERROR;
    }
    Info("norths empty");
    return SUCCESS_X;
  }

  for (auto& xop : northOpts) {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(xop.protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed", xop.protocol());
      continue;
    }

    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    if (northor) {
      //北向代理查询状态
      int ret = northor->RefreshOption(xop);
      if (ret == SUCCESS_X) {
        Info("Refresh north option id:{} of northor:{} success", xop.id(), conf->name);
      } else {
        Error("Refresh north option id:{} of northor:{} failed：{}", xop.id(), conf->name, getErrMsg(ret));
        if (request != NULL) return ret;
      }
    }
  }

  return SUCCESS_X;
}

int NorthApp::createNorths() {
  //获取北向选项数据库所有数据
  std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
  idToNorthOption_.clear();
  int ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->GetAllOption(idToNorthOption_);
  if (ret != SUCCESS_X) {
    Error("GetAllOption failed:{}", getErrMsg(ret));
    return ret;
  }
  if (NorthOptionDBHelper::GetInstance()->GetOptionDB2() != nullptr) {
    ret = NorthOptionDBHelper::GetInstance()->GetOptionDB2()->GetAllOption(idToNorthOption_);
    if (ret != SUCCESS_X) {
      Error("GetAllOption failed:{}", getErrMsg(ret));
      return ret;
    }
  }
  Info("get all northor option from optionDB success");

  //遍历北向代理选项列表
  std::shared_ptr<Northor> northor;
  NorthorConf* conf = nullptr;
  for (auto& it : idToNorthOption_) {
    //如果某个北向创建失败，应该跳过而不是直接返回
    //根据协议类型找到北向代理配置
    conf = pluginMgr_->GetNorthorConfByProtocolName(it.second.protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed:{}", it.second.protocol(), getErrMsg(ret));
      continue;
    }

    //如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    if (northor == nullptr) {
      //初始化北向代理
      ret = initNorth(northor, conf);
      if (ret != SUCCESS_X) {
        Error("init northor name:{} failed: {}, skip northor: {}", conf->name, getErrMsg(ret), conf->name);
        continue;
      }
      Info("init northor name:{} success", conf->name);

      //管理北向代理
      // setNorthByName(conf->name, northor);
    }

    if (it.second.protocol() == "mqtt") {
      if (it.second.id() == "") {
        std::string md5Str = it.second.id() + it.second.name() + it.second.target();
        it.second.set_id(MD5(md5Str).toStr());
      }
      std::string target = it.second.target();
      if (target.find(":") == std::string::npos) {
        target += ":6700";
        it.second.set_target(target);
      }
      if (it.second.breakpoint() == 1) {
        it.second.set_breakpoint(2);  //配置中打开了断点续传，但是北向不检测TF卡返回错误，断点续传也不生效
                                      // bug：53609
      }
    }
    //设置北向插件配置,需要在北向插件update之前把参数刷过去
    std::string optionResult;
    northor->AdvanceRPCNorth(it.second, "config", makeNorthPluginParam(it.second.option()), optionResult);

    //北向代理添加代理选项并自动启动推送
    ret = northor->UpdateOption(it.second);
    if (ret != SUCCESS_X) {
      Error("add north option id:{} of northor:{} failed: {}, skip northor: {}", it.first, conf->name, getErrMsg(ret),
            conf->name);
      continue;
    }
    Info("add north option id:{} of northor:{} success", it.first, conf->name);
    //完全创建成功，才添加到map中
    setNorthByName(conf->name, northor);

  }

  return SUCCESS_X;
}

int NorthApp::destroyNorths() {
  int ret1 = 0;
  int ret2 = 0;
  std::shared_lock<std::shared_mutex> lock(nameToNorthLock_);
  for (auto& nn : nameToNorth_) {
    ret2 = nn.second->FreeNorth();  //释放掉北向代理
    if (ret2 != SUCCESS_X) {
      ret1 = ret2;
      Error("free northor:{} failed:{}", nn.first, getErrMsg(ret2));
    } else {
      Info("free northor:{} success", nn.first);
    }
  }

  return ret1;
}

int NorthApp::initNorth(std::shared_ptr<Northor>& northor, const NorthorConf* conf) {
  int ret = 0;
  if (northor == nullptr) {
    //创建北向代理
    northor = std::make_shared<Northor>();
    ret = pluginMgr_->CreateNorth(conf->name, northor);
    if (ret != SUCCESS_X) {
      Error("create northor name:{} failed:{}", conf->name, getErrMsg(ret));
      return ret;
    }
    Info("create northor name:{} success", conf->name);
  }
  //创建数据中转站并初始化
  INorthPlatform* pl;
  if (conf->path == "local") {
    NorthDataTransitLocal* dt = NorthDataTransitLocal::Instance();
    dt->Init(this, &(cfg_->datatransit));
    pl = dt;
#ifdef GRPC
  } else if (conf->path == "remote") {
    NorthDataTransitRemote* dt = NorthDataTransitRemote::Instance();
    dt->Init(this, &(cfg_->datatransit));
    pl = dt;
#endif
  } else {
    Error("create path:{} datatransit failed:path is not local or remote", conf->path);
    return PARAMS_ERROR;
  }

  //初始化北向代理
  ret = northor->InitNorth(pl);
  if (ret != SUCCESS_X) {
    Error("InitNorth northName:{} failed:{}", conf->name, getErrMsg(ret));
  } else {
    Info("InitNorth northName:{} success", conf->name);
  }
  return ret;
}

std::shared_ptr<Northor> NorthApp::findNorthByName(const std::string& northName) {
  std::shared_lock<std::shared_mutex> lock(nameToNorthLock_);
  auto nn = nameToNorth_.find(northName);
  if (nn != nameToNorth_.end()) {
    return nn->second;
  }
  return nullptr;
}

std::list<XnorthOption> NorthApp::getNorthOptionsByNorthName(const std::string& northName) {
  std::string tempNorthName;
  std::list<XnorthOption> optionsResult;
  std::shared_lock<std::shared_mutex> lock(idToOptionLock_);
  for (auto it = idToNorthOption_.begin(); it != idToNorthOption_.end(); ++it) {
    pluginMgr_->GetNorthName(it->second.protocol(), tempNorthName);
    auto northor = findNorthByName(tempNorthName);
    //获取北向配置时确保北向可用
    if (tempNorthName == northName && northor) {
      //检查是否有动态参数,有则更新
      std::string optionResult = "";
      if (northor->AdvanceRPCNorth(it->second, "dynamicOption", "get", optionResult) == SUCCESS_X &&
          !optionResult.empty()) {
        XnorthOption northOption;
        if (northOption.ParseFromString(optionResult)) {
          it->second.CopyFrom(std::move(northOption));
          NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(it->first, it->second);
        }
      }
      optionsResult.emplace_back(it->second);
    }
  }
  return optionsResult;
}

void NorthApp::setNorthByName(const std::string& northName, const std::shared_ptr<Northor>& northor) {
  nameToNorthLock_.lock();
  nameToNorth_[northName] = northor;
  nameToNorthLock_.unlock();
}

//能用northorname优先用northorName，否则作为protocol
int NorthApp::advancedRPC(const CommonReqMsg* request, std::string& northorName, std::string& result) {
  int ret = PARAMS_ERROR;
  std::shared_ptr<Northor> northor = findNorthByName(request->protocol());
  if (northor) {
    northorName = request->protocol();
  } else {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(request->protocol());
    if (conf == nullptr) {
      Error("GetNorthorConfByProtocolName protocol:{} failed", request->protocol());
      return PARAMS_ERROR;
    }
    northorName = conf->name;
    northor = findNorthByName(northorName);
    //允许先初始化北向
    if (northor == nullptr) {
      ret = initNorth(northor, conf);
      if (ret != SUCCESS_X) {
        Error("init northor name:{} failed:{} when {}", northorName, getErrMsg(ret), request->action());
        return ret;
      }
      Info("init northor name:{} success when {}", northorName, request->action());
      //管理北向代理
      setNorthByName(northorName, northor);
    }
  }
  if (!request->id().empty()) {
    auto optionIt = idToNorthOption_.find(request->id());
    if (optionIt != idToNorthOption_.end()) {
      return northor->AdvanceRPCNorth(optionIt->second, request->action(), request->option(), result);
    }
  }
  return northor->AdvanceRPCNorth(XnorthOption(), request->action(), request->option(), result);
}

std::string NorthApp::makeNorthPluginParam(const std::string& format) {
  NorthPlugin cfg;
  cfg.topicCount = cfg_->northPlugin.topicCount;
  cfg.timeInterval = cfg_->northPlugin.timeInterval;
  cfg.maxThread = cfg_->northPlugin.maxThread;
  cfg.format = format;
  cfg.reserved = cfg_->northPlugin.reserved;
  return xpack::json::encode(cfg);
}

IApp* CreateApp() { return NorthApp::GetInstance(); }

}  // namespace xboard
}  // namespace xbrother
