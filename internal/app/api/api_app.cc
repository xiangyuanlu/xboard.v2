#include "internal/app/api/api_app.h"

#include <algorithm>
#include <unordered_set>
#include <utility>
#include <dirent.h>
#include <fcntl.h>
#include <prometheus/counter.h>
#include <prometheus/text_serializer.h>
#include <stdlib.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#include <fstream>
#include <nlohmann/json.hpp>
#include <streambuf>

#include "configs/config_json.h"
#include "internal/app/tsdb/tsdb_engine_helper.h"
#include "internal/pkg/config/collectconf.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/proto/collect/collect.pb.h"
#include "internal/pkg/proto/event/event.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/proto/settingGroup/setting_group.pb.h"
#include "internal/pkg/proto/settingValues/setting.pb.h"
#include "internal/pkg/proto/strategy/strategy.pb.h"
#include "internal/pkg/proto/tsdb/tsdb.pb.h"
#include "internal/pkg/role/role_manager.h"
#include "pkg/error/error_code.h"
#include "pkg/util/archive/tar/microtar.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/net/url/url.h"
#include "pkg/util/os/dir.h"
#include "pkg/util/os/mount.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/time/x_format.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using google::protobuf::Empty;
using google::protobuf::stringpiece_internal::StringPiece;

static std::string getRelativePrefix() {
  char buf[PATH_MAX] = {0};
  ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (len <= 0) {
    return "";
  }
  std::string exePath(buf, len);
  // binary path: <prefix>/opt/xbrother/xboard/bin/xboard.v2
  // extract <prefix> (everything before the first "/opt")
  auto pos = exePath.find("/opt");
  if (pos == std::string::npos || pos == 0) {
    return "";
  }
  return exePath.substr(0, pos);
}
using google::protobuf::util::JsonStringToMessage;
using google::protobuf::util::MessageToJsonString;
using internal::pkg::proto::collect::BoardList;
using internal::pkg::proto::collect::GetBoardCommunicationResp;
using internal::pkg::proto::collect::GetConfigUiReq;
using internal::pkg::proto::collect::GetConfigUiResp;
using internal::pkg::proto::collect::GetDebugResp;
using internal::pkg::proto::collect::GetDriverDebugResp;
using internal::pkg::proto::collect::GetSpotResp;
using internal::pkg::proto::collect::GetStatusResp;
using internal::pkg::proto::collect::GetTaskCommandResp;
using internal::pkg::proto::collect::GetTaskExportResp;
using internal::pkg::proto::collect::GetValueResp;
using internal::pkg::proto::collect::PostDriverDebugReq;
using internal::pkg::proto::collect::PostDriverSettingReq;
using internal::pkg::proto::collect::PostDriverSettingResp;
using internal::pkg::proto::collect::PostStatusReq;
using internal::pkg::proto::collect::PostValueReq;
using internal::pkg::proto::collect::PostValueResp;
using internal::pkg::proto::collect::ResourceDebugID;
using internal::pkg::proto::collect::SynPostDeviceResp;
using internal::pkg::proto::collect::TaskInfo;
using internal::pkg::proto::collect::TestResp;
using internal::pkg::proto::collect::VirtualReq;
using internal::pkg::proto::common::CommonMsg;
using internal::pkg::proto::common::CommonMsg2;
using internal::pkg::proto::common::CommonReqMsg;
using internal::pkg::proto::common::DebugParams;
using internal::pkg::proto::common::PostControlReq;
using internal::pkg::proto::common::ResourceID;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::TemplateIDs;
using internal::pkg::proto::event::AlarmRuleReq;
using internal::pkg::proto::event::AlarmRuleResp;
using internal::pkg::proto::event::EventInfoReq;
using internal::pkg::proto::event::EventInfoResp;
using internal::pkg::proto::event::FileReq;
using internal::pkg::proto::event::FileResp;
using internal::pkg::proto::event::StringData;
using internal::pkg::proto::north::PostXnorthStatusReq;
using internal::pkg::proto::north::XnorthConfig;
using internal::pkg::proto::north::XnorthConfigList;
using internal::pkg::proto::north::XnorthName;
using internal::pkg::proto::north::XnorthOption;
using internal::pkg::proto::north::XnorthStatus;
using internal::pkg::proto::setting::BatchUpdateSetpointsRequest;
using internal::pkg::proto::setting::BatchUpdateSetpointsResponse;
using internal::pkg::proto::setting::ListSetpointsRequest;
using internal::pkg::proto::setting::ListSetpointsResponse;
using internal::pkg::proto::setting_group::BeginUpdateSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::BeginUpdateSettingGroupPresetResponse;
using internal::pkg::proto::setting_group::CommitUpdateSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::EnableSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::GetEnableSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::GetEnableSettingGroupPresetResponse;
using internal::pkg::proto::setting_group::GetSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::ListSettingGroupsRequest;
using internal::pkg::proto::setting_group::ListSettingGroupsResponse;
using internal::pkg::proto::setting_group::SettingGroup;
using internal::pkg::proto::setting_group::SettingGroupPreset;
using internal::pkg::proto::substitute::BatchDisableSubstitutesRequest;
using internal::pkg::proto::substitute::BatchEnableSubstitutesRequest;
using internal::pkg::proto::substitute::BatchUpdateSubstitutesRequest;
using internal::pkg::proto::substitute::BatchUpdateSubstitutesResponse;

using internal::pkg::proto::strategy::GetStrategyListReq;
using internal::pkg::proto::strategy::GetStrategyListResp;
using internal::pkg::proto::strategy::PageInfo;
using internal::pkg::proto::strategy::PostStrategyRunResp;
using internal::pkg::proto::strategy::PostStrategyStatusReq;
using internal::pkg::proto::strategy::StrategyContent;
using internal::pkg::proto::strategy::StrategyName;
using internal::pkg::proto::strategy::StrategyNames;
using internal::pkg::proto::tsdb::GetHistoryDataReq;
using internal::pkg::proto::tsdb::GetHistoryDataResp;
using internal::pkg::proto::tsdb::GetTsdbConfigResp;
using internal::pkg::proto::tsdb::PostTsdbConfigReq;

namespace xbrother {
namespace xboard {

ApiApp *ApiApp::g_pApiApp = new ApiApp;

ApiApp::ApiApp() : appmgr(nullptr), isStarted(false) {}

ApiApp::~ApiApp() { Stop(); }

ApiApp *ApiApp::GetInstance() { return g_pApiApp; }

int ApiApp::Init(IAppContext *context) {
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  // 根据环境配置组合生成API服务配置
  appmgr = dynamic_cast<AppManager *>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }

  logPath_ = appmgr->GetLogPath();

  AppConf *appConf = appmgr->GetAppConfByName("api");
  if (!appConf) {
    Error("GetAppConfByName api return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<ApiConf>(appConf->conf, api_json, cfg_);

  if (cfg_->ip.empty() || cfg_->port < 0) {
    Error("api app ip:{} port:{} params err", cfg_->ip, cfg_->port);
    return PARAMS_ERROR;
  }

  const auto& haConf = appmgr->GetHAConf();
  if (xbrother::RoleManager::Instance().IsDrHotStandby()) {
    Info("ApiApp HA DR hot-standby enabled, ha_addr={}", haConf.ha_addr);
  }
  return SUCCESS_X;
}

int ApiApp::Start() {
  if (!isStarted) {
    // 启动Http服务
    api_base_ = std::make_unique<handy::MultiBase>(cfg_->loopThreadNum);
    api_server_ = std::make_unique<handy::HttpServer>(api_base_.get());
    if (api_server_->bind("", cfg_->port, true)) {
      Error("bind {}:{} failed:{}", cfg_->ip.c_str(), cfg_->port, strerror(errno));
      return API_BIND_ERROR;
    }

    // 增加采集服务HTTP接口及其回调函数
    api_server_->onGet("/test", std::bind(&ApiApp::GetTest, this, std::placeholders::_1));
    api_server_->onGet("/value", std::bind(&ApiApp::GetValue, this, std::placeholders::_1));
    api_server_->onGet("/collect/value", std::bind(&ApiApp::GetValueKE, this, std::placeholders::_1));
    api_server_->onGet("/debug", std::bind(&ApiApp::GetDebug, this, std::placeholders::_1));
    api_server_->onGet("/info", std::bind(&ApiApp::GetSpot, this, std::placeholders::_1));
    api_server_->onGet("/status", std::bind(&ApiApp::GetStatus, this, std::placeholders::_1));
    api_server_->onGet("/communication", std::bind(&ApiApp::GetCommunication, this, std::placeholders::_1));
    api_server_->onGet("/communication/export", std::bind(&ApiApp::GetCommunicationErrorLog, this, std::placeholders::_1));
    api_server_->onRequest("DELETE", "/delete", std::bind(&ApiApp::DelDevice, this, std::placeholders::_1));
    api_server_->onGet("/task", std::bind(&ApiApp::GetTask, this, std::placeholders::_1));
    api_server_->onGet("/task/export", std::bind(&ApiApp::GetTaskExport, this, std::placeholders::_1));
    api_server_->onGet("/task/command", std::bind(&ApiApp::GetTaskCommand, this, std::placeholders::_1));
    api_server_->onGet("/local_storage", std::bind(&ApiApp::GetLocalStorage, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/value", std::bind(&ApiApp::PostValue, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/collect/value", std::bind(&ApiApp::PostValueKE, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/status", std::bind(&ApiApp::PostStatus, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/control", std::bind(&ApiApp::PostControl, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/update", std::bind(&ApiApp::PostDevice, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/syn_update", std::bind(&ApiApp::SynPostDevice, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/task", std::bind(&ApiApp::PostTask, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/driver/setting", std::bind(&ApiApp::PostDriverSetting, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/driver/debug", std::bind(&ApiApp::PostDriverDebug, this, std::placeholders::_1));
    api_server_->onGet("/driver/debug", std::bind(&ApiApp::GetDriverDebug, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/updateTemplate", std::bind(&ApiApp::PostUpdateTemplate, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/device/private", std::bind(&ApiApp::PostDevicePrivate, this, std::placeholders::_1));
    api_server_->onGet("/configui", std::bind(&ApiApp::GetConfigUI, this, std::placeholders::_1));
#if defined(ARCH_ARMV5)
    // cmdb资源
    api_server_->onRequest("POST", "/resource", std::bind(&ApiApp::PostResource, this, std::placeholders::_1));
#endif
    // 增加北向服务HTTP接口及其回调函数
    api_server_->onGet("/api/v2/configs/xbroker/xnorth:list", std::bind(&ApiApp::GetXnorthList, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/api/v2/configs/xbroker/xnorth", std::bind(&ApiApp::PostXnorth, this, std::placeholders::_1));
    api_server_->onGet("/api/v2/configs/xbroker/xnorth:progress", std::bind(&ApiApp::GetXnorthProgress, this, std::placeholders::_1));
    api_server_->onGet("/api/v2/configs/xbroker/xnorth/info", std::bind(&ApiApp::GetXnorthInfo, this, std::placeholders::_1));
    api_server_->onGet("/api/v2/configs/xbroker/xnorth/check", std::bind(&ApiApp::GetXnorthStatus, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/api/v2/configs/xbroker/xnorth/refresh", std::bind(&ApiApp::PostXnorthRefresh, this, std::placeholders::_1));
    api_server_->onRequest("DELETE", "/api/v2/configs/xbroker/xnorth/delete", std::bind(&ApiApp::DeleteXnorth, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/api/v2/configs/xbroker/xnorth/update", std::bind(&ApiApp::PostXnorthUpdate, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/api/v2/configs/xbroker/xnorth/status", std::bind(&ApiApp::PostXnorthStatus, this, std::placeholders::_1));
    api_server_->onRequest(  // 北向通用接口
        "POST", "/api/v2/configs/xbroker/xnorth/advanced", std::bind(&ApiApp::XnorthAdvanced, this, std::placeholders::_1));

    // 增加策略服务HTTP接口及其回调函数
    api_server_->onGet("/strategy/list", std::bind(&ApiApp::GetStrategyList, this, std::placeholders::_1));
    api_server_->onGet("/strategy/info", std::bind(&ApiApp::GetStrategyContent, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/strategy/add", std::bind(&ApiApp::PostStrategyContent, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/strategy/update", std::bind(&ApiApp::PostStrategyContent, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/strategy/delete", std::bind(&ApiApp::DelStrategy, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/strategy/enable", std::bind(&ApiApp::PostStrategyStatus, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/strategy/run", std::bind(&ApiApp::PostStrategyRun, this, std::placeholders::_1));

    // 增加TSDB服务HTTP接口及其回调函数
    api_server_->onGet("/offline_sync", std::bind(&ApiApp::GetHistoryData, this, std::placeholders::_1));
    api_server_->onGet("/xtsdb/get", std::bind(&ApiApp::GetTsdbConfig, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/xtsdb/set", std::bind(&ApiApp::PostTsdbConfig, this, std::placeholders::_1));

    // 增加告警服务HTTP接口及其回调函数
    api_server_->onRequest("POST", "/event/eventInfo", std::bind(&ApiApp::PostEventInfo, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/event/UpdateRuleFile", std::bind(&ApiApp::PostUpdateRuleFile, this, std::placeholders::_1));
    api_server_->onGet("/event/GetRuleFile", std::bind(&ApiApp::GetRuleFile, this, std::placeholders::_1));
    api_server_->onGet("/event/alarmType", std::bind(&ApiApp::GetAlarmType, this, std::placeholders::_1));
    api_server_->onGet("/event/alarmLevel", std::bind(&ApiApp::GetAlarmLevel, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/event/eventExport", std::bind(&ApiApp::PostEventExport, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/event/alarmRule", std::bind(&ApiApp::PostAlarmRule, this, std::placeholders::_1));
    api_server_->onGet("/event/ruleSchema", std::bind(&ApiApp::GetRuleSchema, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/event/setSchema", std::bind(&ApiApp::PostRuleSchema, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/event/compressRule", std::bind(&ApiApp::PostCompressRule, this, std::placeholders::_1));

    // 文件服务接口
    api_server_->onRequest("POST", "/import", std::bind(&ApiApp::FileImport, this, std::placeholders::_1));
    api_server_->onGet("/export", std::bind(&ApiApp::FileExport, this, std::placeholders::_1));
    api_server_->onGet("/export:progress", std::bind(&ApiApp::FileExportProgress, this, std::placeholders::_1));

    // 检活接口，用于monit、重启后检查xboard是否完全启动
    api_server_->onGet("/keep_alive", std::bind(&ApiApp::GetKeepAlive, this, std::placeholders::_1));

    // 北向数据推送日志打印设置接口
    api_server_->onGet("/debug_print", std::bind(&ApiApp::GetDebugPrint, this, std::placeholders::_1));
    // //普罗米修斯指标输出接口
    api_server_->onGet("/metrics", std::bind(&ApiApp::GetMetrics, this, std::placeholders::_1));
    // 取代功能接口
    api_server_->onRequest("POST", "/substitute/update", std::bind(&ApiApp::PostUpdateSubtitute, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/substitute/enable", std::bind(&ApiApp::PostEnableSubtitute, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/substitute/disable", std::bind(&ApiApp::PostDisableSubtitute, this, std::placeholders::_1));

    // 增加定值功能接口
    api_server_->onRequest("POST", "/listSettingGroups", std::bind(&ApiApp::ListSettingGroups, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/getSettingGroupPreset", std::bind(&ApiApp::GetSettingGroupPreset, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/getEnableSettingGroupPreset", std::bind(&ApiApp::GetEnableSettingGroupPreset, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/beginUpdateSettingGroupPreset", std::bind(&ApiApp::BeginUpdateSettingGroupPreset, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/commitUpdateSettingGroupPreset", std::bind(&ApiApp::CommitUpdateSettingGroupPreset, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/enableSettingGroupPreset", std::bind(&ApiApp::EnableSettingGroupPreset, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/listSetPoints", std::bind(&ApiApp::ListSetPoints, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/batchUpdateSetPoints", std::bind(&ApiApp::BatchUpdateSetPoints, this, std::placeholders::_1));

    // HA主备同步接口
    if (xbrother::kEnableHaDataSync) {
      api_server_->onRequest("POST", "/sync/spots", std::bind(&ApiApp::PostSyncSpots, this, std::placeholders::_1));
      api_server_->onRequest("GET", "/sync/latest_timestamp", std::bind(&ApiApp::GetSyncLatestTimestamp, this, std::placeholders::_1));
    }
    api_server_->onGet("/api/v1/ha/status", std::bind(&ApiApp::GetHaCurrentMode, this, std::placeholders::_1));
    api_server_->onRequest("POST", "/api/v1/ha/switch", std::bind(&ApiApp::PostHaSwitchMode, this, std::placeholders::_1));

    // 系统正常退出
    api_server_->onRequest("POST", "/exit", std::bind(&ApiApp::PostSystemExit, this, std::placeholders::_1));
    // 以独立的线程运行
    Info("api app started success ip:{} port:{}", cfg_->ip, cfg_->port);
    std::thread tm([&] { api_base_->loop(); });
    api_main_thread_.swap(tm);
    isStarted = true;
    // registry_ = std::make_shared<prometheus::Registry>();
    // auto &http_counter =
    //     prometheus::BuildCounter().Name("xboard_http_handler_requests_total").Help("Total
    //     numbers of scrapes by HTTP status code").Register(*registry_);
    // counter_map_.emplace("success",
    // std::shared_ptr<prometheus::Counter>(&http_counter.Add({{"code",
    // "200"}}))); counter_map_.emplace("bad_request",
    // std::shared_ptr<prometheus::Counter>(&http_counter.Add({{"code",
    // "400"}})));
    // counter_map_.emplace("not_found",
    // std::shared_ptr<prometheus::Counter>(&http_counter.Add({{"code",
    // "404"}}))); counter_map_.emplace("internal_error",
    // std::shared_ptr<prometheus::Counter>(&http_counter.Add({{"code",
    // "500"}})));
    // counter_map_.emplace("no_content",
    // std::shared_ptr<prometheus::Counter>(&http_counter.Add({{"code",
    // "204"}}))); counter_map_.emplace("not_define",
    // std::shared_ptr<prometheus::Counter>(&http_counter.Add({{"code",
    // "-99"}})));
  }

  return SUCCESS_X;
}

int ApiApp::Stop() {
  if (isStarted) {
    api_base_->exit();
    api_main_thread_.join();
    Info("api app stopped success");
    isStarted = false;
  }
  return SUCCESS_X;
}

std::string ApiApp::GetName() { return "api"; }

std::string ApiApp::GetVersion() { return "0.0.1"; }

void ApiApp::GetTest(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceID request;
  request.set_resource_id(it->second);

  // 调用业务接口
  TestResp response;
  int ret = app->GetTest(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::GetValue(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceID request;
  request.set_resource_id(it->second);

  // 调用业务接口
  GetValueResp response;
  int ret = app->GetValue(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 兼容R4接口debug_id的存在
  response.set_resource_id(it->second);
  response.set_version("2.0");
  it = req.args.find("debug_id");
  if (it == req.args.end()) {
    response.set_debug_id(std::to_string(std::time(nullptr)));
  } else {
    response.set_debug_id(it->second);
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::GetValueKE(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceID request;
  request.set_resource_id(it->second);

  // 调用业务接口
  GetValueKEResp response;
  int ret = app->GetValueKE(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 兼容R4接口debug_id的存在
  response.set_resource_id(it->second);
  response.set_version("2.0");
  it = req.args.find("debug_id");
  if (it == req.args.end()) {
    response.set_debug_id(std::to_string(std::time(nullptr)));
  } else {
    response.set_debug_id(it->second);
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);

  sendOK4(conn, json);
}

void ApiApp::GetDebug(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  auto it2 = req.args.find("debug_id");
  std::string debug_id;
  if (it2 == req.args.end()) {
    debug_id = std::to_string(std::time(nullptr));
    internal::pkg::proto::common::CommonMsg1 DebugResp;
    std::string resp;
    DebugResp.mutable_data()->set_debug_id(debug_id);
    DebugResp.set_error_code("00");
    DebugResp.set_error_msg("succese");
    MessageToJsonString(DebugResp, &resp);
    sendOK3(conn, resp);
    return;
  } else {
    debug_id = it2->second;
  }

  // 构造业务接口参数
  ResourceDebugID request;
  request.set_resource_id(it->second);
  request.set_debug_id(debug_id);

  // 调用业务接口
  CommonMsg response;
  int ret = app->GetDebug(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  sendOK3(conn, response.data());
}

void ApiApp::GetSpot(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceID request;
  request.set_resource_id(it->second);

  // 调用业务接口
  GetSpotResp response;
  int ret = app->GetSpot(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::GetStatus(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  std::vector<std::string> resource_list;
  util::SplitString(it->second, ",", resource_list);
  ResourceIDs request;
  for (auto &resID : resource_list) {
    request.add_resource_id(resID);
  }

  // 调用业务接口
  GetStatusResp response;
  int ret = app->GetStatus(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::GetCommunication(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  std::vector<std::string> resource_list;
  util::SplitString(it->second, ",", resource_list);
  ResourceIDs request;
  for (auto &resID : resource_list) {
    request.add_resource_id(resID);
  }

  // 调用业务接口
  GetBoardCommunicationResp response;
  int ret = app->GetCommunication(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}
void ApiApp::DelDevice(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  std::vector<std::string> resource_list;
  util::SplitString(it->second, ",", resource_list);
  // ps:request只有设备resource_id in 22-10-17
  ResourceIDs request;
  for (auto &v : resource_list) {
    request.add_resource_id(v);
  }

  // 调用业务接口
  Empty response;
  int ret = app->DelDevice(&request, &response);
#if defined(ARCH_ARMV5)
  // 发布删除设备事件
  resourcePublisher.PublishEvent(request);
#endif
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::GetTask(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceID request;
  request.set_resource_id(it->second);

  // 调用业务接口
  CommonMsg response;
  int ret = app->GetTask(&request, &response);
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  // 成功则构造返回值
  sendOK3(conn, response.data());
}

bool WriteTarData(const std::string &fileName, mtar_t *tar) {
  int fd;
  int ret = 0, tarRet = 0;
  char buffer[4096];

  struct stat st;
  if (stat(fileName.c_str(), &st) < 0) {
    Error("fail to get file size {}, error {}", fileName, strerror(errno));
    return false;
  }

  fd = open(fileName.c_str(), O_RDONLY);
  if (fd < 0) {
    Error("open capture file {} failed {}", fileName, strerror(errno));
    return false;
  }

  std::string shardingName = fileName.substr(fileName.find_last_of("/") + 1);
  ret = mtar_write_file_header(tar, shardingName.c_str(), st.st_size);
  if (ret != MTAR_ESUCCESS) {
    Error("mtar_write_file_header {} failed:{}", shardingName, mtar_strerror(ret));
    close(fd);
    return false;
  }

  do {
    ret = read(fd, buffer, 4096);
    if (ret < 0) {
      Error("read capture file {} failed {}", fileName, strerror(errno));
      close(fd);
      return false;
    }

    if (ret > 0) {
      tarRet = mtar_write_data(tar, buffer, ret);
      if (tarRet != MTAR_ESUCCESS) {
        close(fd);
        Error("mtar_write_data failed:{}", mtar_strerror(tarRet));
        return false;
      }
    }
  } while (ret > 0);
  close(fd);
  return true;
}

bool WriteTgzData(const std::string &fileName, gzFile fp) {
  int fd;
  int ret = 0;
  char buffer[4096];
  fd = open(fileName.c_str(), O_RDONLY);
  if (fd < 0) {
    Error("open capture file {} failed {}", fileName, strerror(errno));
    return false;
  }

  do {
    ret = read(fd, buffer, 4096);
    if (ret < 0) {
      Error("read capture file {} failed {}", fileName, strerror(errno));
      close(fd);
      return false;
    }

    if (ret > 0) {
      if (gzwrite(fp, buffer, ret) == 0) {
        Error("gzwrite failed");
        close(fd);
        return false;
      }
    }
  } while (ret > 0);
  close(fd);
  return true;
}

bool MakeTarFile(const std::string &captureDir, const std::string &resFileTar) {
  struct dirent *fileName;
  if (access(captureDir.c_str(), F_OK) != 0) {
    Error(" {} is not exist", captureDir);
    return false;
  }
  int ret = 0;
  mtar_t tar;

  if (access(resFileTar.c_str(), F_OK) == 0) {
    ret = remove(resFileTar.c_str());
    if (ret < 0) {
      Error("fail remove tar file {}, error msg: {}", resFileTar, strerror(errno));
    }
  }

  ret = mtar_open(&tar, resFileTar.c_str(), "w");
  if (ret != MTAR_ESUCCESS) {
    Error("mtar_open {} failed:{}", resFileTar, mtar_strerror(ret));
    return false;
  }

  std::string resFile = captureDir;
  if (!WriteTarData(resFile, &tar)) {
    mtar_close(&tar);
    return false;
  }

  ret = mtar_finalize(&tar);
  if (ret != MTAR_ESUCCESS) {
    mtar_close(&tar);
    Error("mtar_finalize failed:{}", mtar_strerror(ret));
    return false;
  }
  mtar_close(&tar);
  return true;
}

bool MakeTgzFile(const std::string &resFileTGZ, const std::string &resFileTar) {
  int ret;
  if (access(resFileTGZ.c_str(), F_OK) == 0) {
    ret = remove(resFileTGZ.c_str());
    if (ret < 0) {
      Error("fail remove tgz file {}, error msg: {}", resFileTGZ, strerror(errno));
    }
  }

  gzFile fp = gzopen(resFileTGZ.c_str(), "wb");
  if (fp == NULL) {
    Error("gzopen {} failed", resFileTGZ);
    return false;
  }

  if (!WriteTgzData(resFileTar, fp)) {
    gzclose(fp);
    return false;
  }
  gzclose(fp);

  // 删除 ta 包
  ret = remove(resFileTar.c_str());
  if (ret < 0) {
    Error("fail remove tar file {}, error msg: {}", resFileTar, strerror(errno));
  }

  return true;
}

struct FileInfo {
  std::string fileName;
  time_t mTime;
};

bool compareLastModified(const FileInfo &first, const FileInfo &second) { return first.mTime > second.mTime; }

std::string FindLatestShareding(const std::string &captureDir) {
  struct dirent *fileEntry;
  DIR *dir = opendir(captureDir.c_str());
  if (dir == NULL) {
    return "";
  }

  std::vector<FileInfo> files;
  while ((fileEntry = readdir(dir)) != NULL) {
    if ((strcmp(fileEntry->d_name, ".") == 0) || (strcmp(fileEntry->d_name, "..") == 0)) {
      continue;
    }
    std::string fileName = captureDir + "/" + fileEntry->d_name;
    struct stat st;
    if (stat(fileName.c_str(), &st) == 0) {
      FileInfo fileInfo;
      fileInfo.fileName = fileName;
      fileInfo.mTime = st.st_mtime;
      files.push_back(fileInfo);
    } else {
      Error("fail to stat file {}, error msg: {}", fileName, strerror(errno));
    }
  }
  closedir(dir);

  if (!files.empty()) {
    sort(files.begin(), files.end(), compareLastModified);
    return files.at(0).fileName;
  }
  return "";
}

void ApiApp::GetTaskExport(const handy::HttpConnPtr &conn) {
  std::lock_guard<std::mutex> lock(task_mutex_);
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "no resource id");
    return;
  }

  std::string captureDir;
  if (tfMountPath_.empty()) {
    // 存储在本地磁盘
    captureDir = getRelativePrefix() + "/opt/data/PacketCapture/capture";
  } else {
    // 存储在 tf 卡
    captureDir = std::string(tfMountPath_ + "/PacketCapture") + "/capture";
  }

  if (access(captureDir.c_str(), F_OK) != 0) {
    sendERROR(conn, NOT_EXIST_ERROR, "no captureDir");
    return;
  }

  //if (tfMountPath_.empty()) {
    int ret;
    // 对抓包原文件进行tar打包
    std::string resFileTar = std::string(captureDir.c_str()) + ".tar";
    if (!MakeTarFile(captureDir, resFileTar)) {
      sendERROR(conn, UNKNOW_ERROR, "fail to make tar");
      return;
    }
    // 对tar打包文件进行zlib压缩
    std::string resFileTGZ = captureDir + ".tgz";

    // 对 tar 包压缩
    if (!MakeTgzFile(resFileTGZ, resFileTar)) {
      sendERROR(conn, UNKNOW_ERROR, "fail to make tgz");
      return;
    }
  //}

  // 检查是否有path参数，决定文件最终位置
  std::string finalFilePath = captureDir + ".tgz";
  auto it_path = req.args.find("path");
  if (it_path != req.args.end() && !it_path->second.empty()) {
    // 使用参数中的path作为下载路径
    std::string down_path = it_path->second;
    Info("down_path {} is not empty", down_path);
    // 创建目标目录（如果不存在）
    if (access(down_path.c_str(), F_OK) != 0) {
      if (createDir(down_path.c_str(), 0755) != 0) {
        Error("createDir {} failed", down_path);
        sendERROR(conn, UNKNOW_ERROR, "fail to create down_path");
        return;
      }
    }

    // 移动文件到目标路径
    finalFilePath = down_path + "/capture.tgz";
    if (rename(resFileTGZ.c_str(), finalFilePath.c_str()) != 0) {
      if (errno != EXDEV) {
        Error("rename {} to {} failed: {}", resFileTGZ, finalFilePath, strerror(errno));
        sendERROR(conn, UNKNOW_ERROR, "fail to move file");
        return;
      }
      // 跨文件系统：使用 sendfile 零拷贝
      int srcFd = open(resFileTGZ.c_str(), O_RDONLY);
      int dstFd = open(finalFilePath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
      if (srcFd < 0 || dstFd < 0) {
        if (srcFd >= 0) close(srcFd);
        if (dstFd >= 0) close(dstFd);
        Error("open failed for cross-device move: {} -> {}: {}", resFileTGZ, finalFilePath, strerror(errno));
        sendERROR(conn, UNKNOW_ERROR, "fail to move file");
        return;
      }
      struct stat st;
      fstat(srcFd, &st);
      off_t offset = 0;
      ssize_t sent = sendfile(dstFd, srcFd, &offset, st.st_size);
      close(srcFd);
      close(dstFd);
      if (sent != st.st_size) {
        Error("sendfile {} to {} failed: {}", resFileTGZ, finalFilePath, strerror(errno));
        unlink(finalFilePath.c_str());
        sendERROR(conn, UNKNOW_ERROR, "fail to move file");
        return;
      }
      unlink(resFileTGZ.c_str());
    }
  }
  // 如果没有path参数，文件保持在captureDir位置，finalFilePath已经是captureDir + ".tgz"

  // 成功则构造返回值
  std::string json;
  GetTaskExportResp response;
  if(it_path != req.args.end() && !it_path->second.empty()) {
    response.set_filename("capture.tgz");
  } else {
    response.set_filename(captureDir + ".tgz");
  }
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::GetCommunicationErrorLog(const handy::HttpConnPtr &conn) {
  std::lock_guard<std::mutex> lock(task_mutex_);
  std::string errlog = logPath_ + "/" + "xboardError.log";
  if (access(errlog.c_str(), F_OK) != 0) {
    sendERROR(conn, NOT_EXIST_ERROR, "");
    return;
  }
  std::string json;
  GetTaskExportResp response;
  response.set_filename(errlog);
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::GetTaskCommand(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceID request;
  request.set_resource_id(it->second);

  // 调用业务接口
  CommonMsg response;
  int ret = app->GetTaskCommand(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  sendOK3(conn, response.data());
}

void ApiApp::PostValue(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostValueReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.resource_id().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  PostValueToWebResp response;
  int ret = app->PostValue(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

void ApiApp::PostValueKE(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostValueReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.resource_id().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  PostValueKEResp response;
  int ret = app->PostValueKE(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::PostStatus(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  Info("PostStatus Enter 1");
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  Info("PostStatus Enter 2");
  // 检查HTTP请求合法性
  PostStatusReq request;
  auto body = conn.getRequest().getBody();

  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  Info("PostStatus Enter 3");
  if (request.resource_id_size() == 0) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  Info("PostStatus Enter 4");
  // 调用业务接口
  Empty response;
  int ret = app->PostStatus(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  Info("PostStatus Enter 5");
  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
  Info("PostStatus Enter 6");
}

void ApiApp::PostControl(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostControlReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.resource_id().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->PostControl(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::PostDevice(const handy::HttpConnPtr &conn) {
  Info("receive post update device request");
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    Error("collect app has not been inited");
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  Info("PostDevice Enter 2");
  // 检查HTTP请求合法性
  ResourceIDs request;
  // ps:request只含有设备resource_id in 22-10-21
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  Info("PostDevice Enter 3");
  if (request.resource_id_size() == 0) {
    Error("receive resource is empty");
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  Info("PostDevice Enter 4");
  // 调用业务接口
  Empty response;
  int ret = app->PostDevice(&request, &response);
  Info("PostDevice Enter 5");
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    Error("fail to post device, error {}", ret);
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  Info("PostDevice Enter 6");
  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
  Info("PostDevice Enter 7");
}

void ApiApp::SynPostDevice(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  BoardList request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.board_list_size() == 0) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 调用业务接口
  CommonMsg2 response;
  Info(" ++++++ start syn_post_dev");
  int ret = app->SynPostDevice(&request, &response);
  Info("stop syn_post_dev");
  // 失败则回复失败
  if (std::stoi(response.error_code()) != SUCCESS_X) {
    response.set_error_msg(getErrMsg(ret));
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK(conn, json);
}

void ApiApp::PostTask(const handy::HttpConnPtr &conn) {
  std::lock_guard<std::mutex> lock(task_mutex_);
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  TaskInfo request;
  auto body = conn.getRequest().getBody();
  Info("receive request from xweb, body {}", body.data());
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.resource_id().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  std::string capPath;
  if (tfMountPath_.empty()) {
    // 存储在本地磁盘
    capPath = getRelativePrefix() + "/opt/data/PacketCapture";
  } else {
    // 存储在 tf 卡
    capPath = tfMountPath_ + "/" + "PacketCapture";
  }

  // 如果抓包目录不存在则创建
  if (access(capPath.c_str(), F_OK) != 0) {
    if (createDir(capPath.c_str(), 0755) != 0) {
      Error("createDir {} failed, errno:{} ({})", capPath.c_str(), errno, strerror(errno));
      sendERROR(conn, UNKNOW_ERROR, "");
      return;
    }
  }

  // 检查存储空间
  if (request.mode() == CaptureMode::CAPTURE_LOCAL_STORAGE) {
    struct stat statbuf;
    if ((lstat(capPath.c_str(), &statbuf) < 0) && (errno == ENOMEM)) {
      Error("memory is full", capPath.c_str());
      sendERROR(conn, MEMORY_FULL_ERROR, "存储空间不足");
      return;
    }
  }

  request.set_file_path(std::string(capPath.c_str()) + "/capture");
  std::string raw = body.data();
  // 调用业务接口
  Empty response;
  int ret = app->PostTask(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::PostDriverSetting(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostDriverSettingReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.board_type().empty() || request.transfer().empty() || request.protocol().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  CommonMsg response;
  int ret = app->PostDriverSetting(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  sendOK3(conn, response.data());
}

void ApiApp::PostDriverDebug(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostDriverDebugReq request;
  auto body = conn.getRequest().getBody();

  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  // if (request.debug_id().empty()) {
  // 	sendERROR(conn, PARAMS_ERROR, "");
  // 	return;
  // }

  // 调用业务接口
  CommonMsg response;
  int ret = app->PostDriverDebug(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  response.set_data("{}");
  sendOK4(conn, response.data());
}

void ApiApp::GetDriverDebug(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("debug_id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  ResourceDebugID request;
  request.set_resource_id(it->second);
  request.set_debug_id(std::to_string(std::time(nullptr)));

  // 调用业务接口
  CommonMsg response;
  int ret = app->GetDriverDebug(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  sendOK3(conn, response.data());
}

void ApiApp::PostUpdateTemplate(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  TemplateIDs request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.device_type_size() == 0) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 调用业务接口
  Empty response;
  int ret = app->PostUpdateTemplate(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  auto northApp = getNorthApp();
  if (northApp != nullptr) {
    // 调用业务接口
    Empty response;
    // int ret = northApp->PostXnorthRefresh(NULL, &response);
    northApp->PostXnorthRefresh(NULL, &response);
  }
#if defined(ARCH_ARMV5)
  // 发布点表变更事件，注意：订阅者接收到事件是异步的
  resourcePublisher.PublishEvent(request);
#endif
  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::PostDevicePrivate(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  int ret = 0;
  CommonMsg response;
  auto body = conn.getRequest().getBody();
  // 检查HTTP请求合法性
  VirtualReq request;
  try {
    auto bodyJs = nlohmann::json::parse(body.toString());
    request.set_resource_id(bodyJs["resource_id"]);
    request.set_operate(bodyJs["operate"]);
    if (bodyJs["data"].is_string()) {
      request.set_data(bodyJs["data"]);
    } else {
      request.set_data(bodyJs["data"].dump());
    }

  } catch (const std::exception &e) {
    Error("parse json failed!");
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  if (request.resource_id().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  ret = app->VirtualOperate(&request, &response);

  // 调用业务接口

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  sendOK3(conn, response.data());
}

void ApiApp::GetConfigUI(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 构造业务接口参数
  auto req = conn.getRequest();
  auto it = req.args.find("protocol");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  GetConfigUiReq request;
  request.set_protocol(it->second);

  // 调用业务接口
  GetConfigUiResp response;
  int ret = app->GetConfigUI(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

#if defined(ARCH_ARMV5)
// ps：仅AU02上的模块使用，例如北向
// 设备添加或更新时先调用PostDevice接口再调用PostResource接口，
// 但是PostDevice是collect_app使用，只传了resource_id的参数
void ApiApp::PostResource(const handy::HttpConnPtr &conn) {
  nlohmann::json resourceGroup = nlohmann::json::parse(conn.getRequest().getBody().toString());
  // 发布更新设备事件
  resourcePublisher.PublishEvent(resourceGroup);
  sendOK(conn, "");
}
#endif

void ApiApp::ListSettingGroups(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  ListSettingGroupsRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  ListSettingGroupsResponse response;
  int ret = app->ListSettingGroups(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

void ApiApp::GetSettingGroupPreset(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  GetSettingGroupPresetRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);

  if (request.name().empty() || request.setting_group_preset_name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  SettingGroupPreset response;
  int ret = app->GetSettingGroupPreset(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

void ApiApp::GetEnableSettingGroupPreset(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  // 检查HTTP请求合法性
  GetEnableSettingGroupPresetRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }
  // 调用业务接口
  GetEnableSettingGroupPresetResponse response;
  int ret = app->GetEnableSettingGroupPreset(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::BeginUpdateSettingGroupPreset(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  BeginUpdateSettingGroupPresetRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  BeginUpdateSettingGroupPresetResponse response;
  int ret = app->BeginUpdateSettingGroupPreset(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::CommitUpdateSettingGroupPreset(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  CommitUpdateSettingGroupPresetRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty() || request.token().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->CommitUpdateSettingGroupPreset(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::EnableSettingGroupPreset(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  EnableSettingGroupPresetRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty() || request.setting_group_preset_name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->EnableSettingGroupPreset(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::ListSetPoints(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  ListSetpointsRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  ListSetpointsResponse response;
  int ret = app->ListSetPoints(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

void ApiApp::BatchUpdateSetPoints(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  BatchUpdateSetpointsRequest request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (request.name().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  BatchUpdateSetpointsResponse response;
  int ret = app->BatchUpdateSetPoints(&request, &response);

  // 构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR2(conn, json, ret, getErrMsg(ret));
    return;
  }
  sendOK4(conn, json);
}

void ApiApp::GetXnorthList(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  // 构造业务接口参数
  XnorthName request;
  // 解析请求参数,默认是mqtt
  auto reqArgs = conn.getRequest().args;
  auto it = reqArgs.find("northor");
  if (it == reqArgs.end()) {
    request.set_name("MqttNorth");
  } else {
    request.set_name(it->second);
  }

  // 调用业务接口
  XnorthConfigList response;
  int ret = app->GetXnorthList(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK2(conn, json);
}

void ApiApp::PostXnorth(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  XnorthConfig request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.payload().guid().empty() && request.payload().protocol().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "参数错误");
    return;
  }

  // 调用业务接口
  XnorthConfig response;
  int ret = app->PostXnorth(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

// 获取创建时的进度
void ApiApp::GetXnorthProgress(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 构造业务参数
  CommonReqMsg request;
  auto reqArgs = conn.getRequest().args;
  auto it = reqArgs.find("protocol");
  if (it == reqArgs.end()) {
    sendERROR1(conn, PARAMS_ERROR, "参数错误");
    return;
  }
  request.set_protocol(it->second);
  request.set_action("xnorth:progress");
  // 可选参数
  it = reqArgs.find("option");
  if (it != reqArgs.end()) {
    request.set_option(it->second);
  }

  // 调用业务接口
  ProgressMsg response;
  int ret = app->GetProgressMsg(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::GetXnorthInfo(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  XnorthConfig request;
  request.set_id(it->second);

  // 调用业务接口
  XnorthConfig response;
  int ret = app->GetXnorthInfo(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostEventInfo(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  EventInfoReq request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);

  // 调用业务接口
  EventInfoResp response;
  int ret = app->PostEventInfo(&request, &response);
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  auto page = response.mutable_page();
  page->set_number(request.number());
  page->set_size(request.size());
  page->set_total(response.events_size());

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostEventConfirm(const handy::HttpConnPtr &conn) {}

void ApiApp::GetXnorthStatus(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  XnorthConfig request;
  request.set_id(it->second);

  // 调用业务接口
  XnorthStatus response;
  int ret = app->GetXnorthStatus(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostXnorthRefresh(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto body = conn.getRequest().getBody();
  XnorthID request;
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.id().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->PostXnorthRefresh(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::DeleteXnorth(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("id");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  XnorthConfig request;
  request.set_id(it->second);

  // 调用业务接口
  Empty response;
  int ret = app->DelXnorth(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::PostXnorthUpdate(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  XnorthConfig request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.payload().guid().empty() && request.payload().protocol().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  XnorthConfig response;
  int ret = app->PostXnorth(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostXnorthStatus(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR1(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostXnorthStatusReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.payload().guid().empty() && request.payload().protocol().empty()) {
    sendERROR1(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->PostXnorthStatus(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR1(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

/**
 * @brief 北向拓展接口，所有新增接口由此分发
 *
 * @param action 必须，指名接口类型
 * @param protocol 必须，用于查找服务等，优先被视为northorName
 * @param id 可选，用于查找配置等
 * @param option 可选，用于自定义参数
 * @param post_body 可选，用于自定义参数
 * @return 直接返回完整的结果
 */
void ApiApp::XnorthAdvanced(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto actionIt = req.args.find("action");
  auto protocolIt = req.args.find("protocol");

  if (actionIt == req.args.end() || protocolIt == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  // 构造业务接口请求参数
  CommonReqMsg reqMsg;
  reqMsg.set_action(actionIt->second);
  reqMsg.set_protocol(protocolIt->second);
  // 可选参数
  auto idIt = req.args.find("id");
  if (idIt != req.args.end()) {
    reqMsg.set_id(idIt->second);
  }
  auto optionArg = req.args.find("option");
  if (optionArg != req.args.end()) {
    reqMsg.set_option(optionArg->second);
  } else {
    reqMsg.set_option(req.getBody().toString());
  }

  CommonMsg respMsg;
  auto app = getNorthApp();
  int ret = app->AdvancedRPC(&reqMsg, &respMsg);
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  if (respMsg.data().empty())
    sendOK(conn, "");
  else
    sendOK3(conn, respMsg.data());
}

void ApiApp::GetStrategyList(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getStrategyApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("number");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  int number = atoi(it->second.c_str());
  it = req.args.find("size");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  int size = atoi(it->second.c_str());
  if (number <= 0 || size <= 0) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  GetStrategyListReq request;
  request.set_number(number);
  request.set_size(size);

  // 调用业务接口
  GetStrategyListResp response;
  int ret = app->GetStrategyList(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 跟前端相关但业务无关的字段在API构造
  int start_index = (number - 1) * size + 1;
  int total = response.strategy_size();
  for (int i = 0; i < total; ++i) {
    response.mutable_strategy(i)->set_id(start_index++);
  }

  PageInfo *page = response.mutable_page();
  page->set_number(std::to_string(number));
  page->set_size(std::to_string(size));
  // page->set_total(total);
  page->set_total(response.total());

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

void ApiApp::GetStrategyContent(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getStrategyApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("name");
  if (it == req.args.end() || it->second.empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口参数
  StrategyName request;
  std::string decode_name = UrlDecode(it->second);
  request.set_name(decode_name);

  // 调用业务接口
  StrategyContent response;
  int ret = app->GetStrategyContent(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::PostStrategyContent(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getStrategyApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  StrategyContent request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.name().empty() || request.groups_size() == 0 || request.action().key().empty() || request.action().value().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->PostStrategyContent(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::DelStrategy(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getStrategyApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  StrategyNames request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.names_size() == 0) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->DelStrategy(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::PostStrategyStatus(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getStrategyApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostStrategyStatusReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.name().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->PostStrategyStatus(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::PostStrategyRun(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getStrategyApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  StrategyName request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }
  if (request.name().empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 调用业务接口
  PostStrategyRunResp response;
  int ret = app->PostStrategyRun(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::GetHistoryData(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getTsdbApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto it = req.args.find("action");
  if (it == req.args.end() || it->second != "get_data") {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  it = req.args.find("time_begin");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  time_t begin = util::Str2UnixTime(it->second.replace(it->second.find("%20"), 3, " "), "%d-%d-%d %d:%d:%d");
  it = req.args.find("time_end");
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  time_t end;
  if (it->second == "-1") {
    end = time(nullptr);
  } else {
    end = util::Str2UnixTime(it->second.replace(it->second.find("%20"), 3, " "), "%d-%d-%d %d:%d:%d");
  }
  it = req.args.find("oid");
  if (it == req.args.end() || it->second.empty()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  std::vector<std::string> resource_list;
  util::SplitString(it->second, ",", resource_list);

  // 构造业务接口参数
  GetHistoryDataReq request;
  request.set_begin(begin);
  request.set_end(end);
  for (auto &v : resource_list) {
    request.add_resource_id(v);
  }

  // 调用业务接口
  GetHistoryDataResp response;
  int ret = app->GetHistoryData(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK4(conn, json);
}

void ApiApp::PostSyncSpots(const handy::HttpConnPtr &conn) {
  try {
    auto engine = TsdbEngineHelper::GetInstance()->GetTsdbEngine();
    if (engine == nullptr) {
      Error("PostSyncSpots: TsdbEngine is NULL");
      sendERROR(conn, ENGINE_EIXT_ERROR, "TsdbEngine NULL");
      return;
    }
    // 解析 JSON body: {"sync_end": xxx, "changed_spots": [...]}
    auto body = conn.getRequest().getBody();
    auto jsonData = nlohmann::json::parse(body.data(), body.data() + body.size());

    uint64_t syncEnd = 0;
    std::vector<SpotValue> changedSpots;

    if (jsonData.is_object() && jsonData.contains("changed_spots")) {
      syncEnd = jsonData.value("sync_end", (uint64_t)0);

      auto jsonArr = jsonData["changed_spots"];
      if (jsonArr.is_array()) {
        changedSpots.reserve(jsonArr.size());
        for (auto &item : jsonArr) {
          SpotValue sv;
          sv.resource_id = item.value("resource_id", "");
          sv.value = item.value("value", "");
          sv.timestamp = item.value("timestamp", (uint64_t)0);
          sv.status = static_cast<XbrotherStatus>(item.value("status", 0));
          sv.quality = item.value("quality", (uint16_t)0);
          if (!sv.resource_id.empty() && sv.timestamp > 0) {
            changedSpots.push_back(std::move(sv));
          }
        }
      }
    } else {
      sendERROR(conn, PARAMS_ERROR, "expected JSON object with sync_end and changed_spots");
      return;
    }

    // 无变化点时仍要写入全量：仅当从未同步过任何测点时才直接返回
    if (changedSpots.empty()) {
      std::lock_guard<std::mutex> earlyLock(lastSyncStateLock_);
      if (lastSyncState_.empty()) {
        sendOK(conn, "");
        return;
      }
    }

    // 如果 syncEnd 为 0，使用变化点中的最大时间戳
    if (syncEnd == 0) {
      for (auto &sv : changedSpots) {
        if (sv.timestamp > syncEnd) syncEnd = sv.timestamp;
      }
    }

    // 构建本次变化点的 resource_id 集合
    std::unordered_set<std::string> changedRids;
    for (auto &sv : changedSpots) {
      changedRids.insert(sv.resource_id);
    }

    // 分批写入 TSDB，避免一次性构建超大 vector 抬高内存峰值
    const size_t kInsertBatchSize = 5000;
    std::vector<SpotValue> insertBatch;
    insertBatch.reserve(kInsertBatchSize);

    size_t changedInserted = 0;
    size_t filledInserted = 0;
    int flushRet = SUCCESS_X;

    auto flushBatch = [&]() -> bool {
      if (insertBatch.empty()) {
        return true;
      }
      flushRet = engine->Insert(insertBatch);
      insertBatch.clear();
      if (flushRet != SUCCESS_X) {
        Error("PostSyncSpots: TsdbEngine Insert failed:{}", getErrMsg(flushRet));
        return false;
      }
      return true;
    };

    {
      std::lock_guard<std::mutex> lock(lastSyncStateLock_);

      // 1. 加入所有变化点，同时更新 lastSyncState_
      for (auto &sv : changedSpots) {
        insertBatch.push_back(sv);
        lastSyncState_[sv.resource_id] = std::make_pair(sv.value, sv.timestamp);
        ++changedInserted;
        if (insertBatch.size() >= kInsertBatchSize && !flushBatch()) {
          break;
        }
      }

      // 2. 对 lastSyncState_ 中已知但本次未变化的测点，用上次值 + sync_end 时间戳补一条
      if (flushRet == SUCCESS_X) {
        for (std::unordered_map<std::string, std::pair<std::string, uint64_t> >::iterator iter =
                 lastSyncState_.begin();
             iter != lastSyncState_.end(); ++iter) {
          const auto &rid = iter->first;
          auto &state = iter->second;
          if (changedRids.count(rid) == 0) {
            SpotValue fill;
            fill.resource_id = rid;
            fill.value = state.first;
            fill.timestamp = syncEnd;
            fill.status = XbrotherStatus::Normal;
            fill.quality = 0;
            insertBatch.push_back(std::move(fill));
            ++filledInserted;

            state.second = syncEnd;
            if (insertBatch.size() >= kInsertBatchSize && !flushBatch()) {
              break;
            }
          }
        }
      }

      // 3. flush 尾批
      if (flushRet == SUCCESS_X) {
        flushBatch();
      }
    }

    if (flushRet != SUCCESS_X) {
      sendERROR(conn, flushRet, getErrMsg(flushRet));
      return;
    }

    // 更新备机最新接收时间戳
    uint64_t prev = latestReceivedTs_.load();
    while (syncEnd > prev && !latestReceivedTs_.compare_exchange_weak(prev, syncEnd)) {}

    Info("PostSyncSpots: received {} changed spots, filled {} unchanged spots, total inserted {}, latestTs={}",
         changedSpots.size(), filledInserted, changedInserted + filledInserted, latestReceivedTs_.load());
    sendOK(conn, "");
  } catch (const std::exception &e) {
    Error("PostSyncSpots exception: {}", e.what());
    sendERROR(conn, PARAMS_ERROR, e.what());
  }
}

void ApiApp::GetSyncLatestTimestamp(const handy::HttpConnPtr &conn) {
  nlohmann::json resp;
  resp["timestamp"] = latestReceivedTs_.load();
  sendOK(conn, resp.dump());
}

void ApiApp::GetHaCurrentMode(const handy::HttpConnPtr &conn) {
  nlohmann::json resp;
  resp["mode"] = xbrother::RoleManager::Instance().GetCurrentMode();
  sendOK3(conn, resp.dump());
}

void ApiApp::PostHaSwitchMode(const handy::HttpConnPtr &conn) {
  try {
    auto body = conn.getRequest().getBody();
    auto jsonData = nlohmann::json::parse(body.data(), body.data() + body.size());
    std::string mode;
    if (jsonData.is_object() && jsonData.contains("mode")) {
      mode = jsonData["mode"].get<std::string>();
    } else if (jsonData.is_string()) {
      mode = jsonData.get<std::string>();
    } else {
      sendERROR(conn, PARAMS_ERROR, "expected JSON {\"mode\":\"active|standby\"}");
      return;
    }
    int ret = xbrother::RoleManager::Instance().SwitchMode(mode);
    if (ret != SUCCESS_X) {
      sendERROR(conn, ret, getErrMsg(ret));
      return;
    }
    nlohmann::json resp;
    resp["mode"] = xbrother::RoleManager::Instance().GetCurrentMode();
    sendOK3(conn, resp.dump());
  } catch (const std::exception &e) {
    sendERROR(conn, PARAMS_ERROR, e.what());
  }
}

void ApiApp::GetTsdbConfig(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getTsdbApp();
  if (app == nullptr) {
    std::string json_dummy =
        "{\"period\":5,\"storage_time\":1,\"tf_volume\":0,\"use_volume\":0,"
        "\"storage_switch\":0}";
    sendOK4(conn, json_dummy);
    // sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 构造业务接口参数
  Empty request;

  // 调用业务接口
  GetTsdbConfigResp response;
  int ret = app->GetTsdbConfig(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  MessageToJsonString(response, &json, jsop);
  sendOK4(conn, json);
}

void ApiApp::GetLocalStorage(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  char json_resp[128] = {0};
  auto req = conn.getRequest();
  auto it = req.args.find("resource_id");
  if (it == req.args.end()) {
    sendERROR2(conn, json_resp, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  snprintf(json_resp, sizeof(json_resp) - 1, "{\"resource_id\":\"%s\",\"local_storage\":\"0\"}", it->second.c_str());
  // 检查业务服务是否正常起来
  auto app = getTsdbApp();
  if (app == nullptr) {
    Error("GetLocalStorage getTsdbApp() == nullptr, resource_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          it->second);
    sendERROR2(conn, json_resp, AGENT_BOARD_ERROR, getErrMsg(AGENT_BOARD_ERROR));
    return;
  }
  std::string tfMountPath;
  int ret = app->IsTsdbMount(tfMountPath);
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR2(conn, json_resp, ret, getErrMsg(ret));
    return;
  }

  // 获取 tf 卡挂载的绝对路径
  char realMountPath[PATH_MAX];  // 大小必须>PATH——MAX，否则有几率崩溃，在雷电A可复现
  memset(realMountPath, 0, sizeof(realMountPath));
  if (realpath(tfMountPath.c_str(), realMountPath) == NULL) {
    Error("realpath failed, path {}", tfMountPath);
    sendERROR2(conn, json_resp, NOT_EXIST_ERROR, getErrMsg(NOT_EXIST_ERROR));
    return;
  }

  tfMountPath_ = realMountPath;
  Info("capture data will be stored in tf card, mount path {}", tfMountPath_);

  // 成功则构造返回值
  snprintf(json_resp, sizeof(json_resp) - 1, "{\"resource_id\":\"%s\",\"local_storage\":\"1\"}", it->second.c_str());
  sendOK4(conn, json_resp);
}

void ApiApp::PostTsdbConfig(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getTsdbApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  PostTsdbConfigReq request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  if (request.max_event() < 0) {
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  // 调用业务接口
  Empty response;
  int ret = app->PostTsdbConfig(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

// 上传文件 post query参数app=xxx,protocol=xxx
// 其他参数由相应需求决定
// 前端最好上传一个文件二进制流，因为这里读不到header(xweb库原因，22-10-16)
void ApiApp::FileImport(const handy::HttpConnPtr &conn) {
  // 如果需要校验，对应app先给一个文件保存，再校验后app自行移动文件
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto appName = req.args.find("app");
  auto protocolName = req.args.find("protocol");
  if (appName == req.args.end() || protocolName == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 构造业务接口请求参数
  CommonReqMsg fileReq;
  fileReq.set_action("import");
  fileReq.set_protocol(protocolName->second);
  auto optionIt = req.args.find("option");
  if (optionIt != req.args.end()) {
    fileReq.set_option(optionIt->second);
  }

  CommonMsg commonMsg;
  int ret = 0;
  // 对应app给出文件位置
  if (appName->second == "xnorth") {
    auto app = getNorthApp();
    ret = app->FileService(&fileReq, &commonMsg);
    if (ret != SUCCESS_X) {
      sendERROR(conn, ret, getErrMsg(ret));
      return;
    }
    handy::Slice fileBody = conn.getRequest().getBody();
    // 直接将二进制流写入文件
    handy::file::writeContent(commonMsg.data(), fileBody.toString());
    Info("xboard write file: {}, size: {}", commonMsg.data(), fileBody.size());
    // 文件校验（如果不需要校验，在这之前在分支处结束接口）
    // 校验成功后，对应业务自行后续操作，例如移动文件
    fileReq.set_action("check");
    ret = app->FileService(&fileReq, &commonMsg);
    if (ret != SUCCESS_X) {
      sendERROR(conn, ret, commonMsg.data());
      return;
    }
  } else {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  sendOK(conn, "");
}

// 下载文件 get query参数app=xxx,protocol=xxx
// 其他参数由相应需求决定
void ApiApp::FileExport(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto appName = req.args.find("app");
  auto protocolName = req.args.find("protocol");
  if (appName == req.args.end() || protocolName == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 构造业务接口请求参数
  CommonReqMsg fileReq;
  fileReq.set_action("export");
  fileReq.set_protocol(protocolName->second);

  CommonMsg commonMsg;
  int ret = 0;
  // 对应app给出文件位置
  if (appName->second == "xnorth") {
    auto tableOption = req.args.find("option");
    if (tableOption == req.args.end()) {
      sendERROR(conn, PARAMS_ERROR, "");
      return;
    }
    fileReq.set_option(tableOption->second);

    auto app = getNorthApp();
    ret = app->FileService(&fileReq, &commonMsg);
  } else {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  if (access(commonMsg.data().c_str(), F_OK) != 0) {
    sendERROR(conn, NOT_EXIST_ERROR, commonMsg.data() + ": file not exist!");
    return;
  };
  conn.sendFile(commonMsg.data());
}

void ApiApp::FileExportProgress(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto appName = req.args.find("app");
  auto protocolName = req.args.find("protocol");
  if (appName == req.args.end() || protocolName == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 构造业务接口请求参数
  CommonReqMsg request;
  request.set_action("export:progress");
  request.set_protocol(protocolName->second);

  ProgressMsg responseMsg;
  int ret = 0;
  // 对应app给出文件资源加载进度
  if (appName->second == "xnorth") {
    auto app = getNorthApp();

    auto _option = req.args.find("option");
    if (_option != req.args.end()) {
      request.set_option(_option->second);
      ret = app->GetProgressMsg(&request, &responseMsg);
    }

  } else {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }
  // 成功则构造返回值
  std::string json;
  MessageToJsonString(responseMsg, &json);
  sendOK2(conn, json);
}

void ApiApp::GetKeepAlive(const handy::HttpConnPtr &conn) {
  // OpDebug("api keep alive");
  Empty response;

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::GetDebugPrint(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  auto req = conn.getRequest();

  DebugParams params;
  std::string paramStr;
  auto it = req.args.find("rid");  // 查询的测点ID
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  paramStr = "rid=" + it->second + ";";
  it = req.args.find("ts");  // 查询时长 单位：分钟
  if (it == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }
  paramStr += "ts=" + it->second + ";";
  // 检查业务服务是否正常起来
  auto app = getNorthApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  params.set_params(paramStr);
  Empty response;
  auto res = app->DebugPrint(&params, &response);
  if (res != SUCCESS_X) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}
void ApiApp::GetMetrics(const handy::HttpConnPtr &conn) {
  // 获取采集指标
  auto app = getCollectApp();
  std::string textInfo;
  if (app != nullptr) {
    Empty request;
    app->GetMetrics(&request, textInfo);
  }
  conn.getResponse().body = textInfo;
  conn.getResponse().headers["Content-Type"] = "text/plain; version=0.0.4";
  conn.sendResponse();
}

void ApiApp::PostUpdateSubtitute(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  BatchUpdateSubstitutesRequest request;
  auto body = conn.getRequest().getBody();

  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  // 调用业务接口
  CommonMsg response;
  int ret = app->PostUpdateSubtitute(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则返回请求值
  sendOK(conn, body.toString());
}

void ApiApp::PostEnableSubtitute(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  BatchEnableSubstitutesRequest request;
  auto body = conn.getRequest().getBody();

  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  // 调用业务接口
  CommonMsg response;
  int ret = app->PostEnableSubtitute(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

void ApiApp::PostDisableSubtitute(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getCollectApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 检查HTTP请求合法性
  BatchDisableSubstitutesRequest request;
  auto body = conn.getRequest().getBody();
  auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
  if (!sts.ok()) {
    Error("{} Json format error :{}", __FUNCTION__, body.toString());
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  // 调用业务接口
  CommonMsg response;
  int ret = app->PostDisableSubtitute(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK(conn, json);
}

CollectApp *ApiApp::getCollectApp() {
  auto app = appmgr->GetAppByName("collect");
  if (app == nullptr) {
    return nullptr;
  }
  return dynamic_cast<CollectApp *>(app.get());
}

NorthApp *ApiApp::getNorthApp() {
  auto app = appmgr->GetAppByName("north");
  if (app == nullptr) {
    return nullptr;
  }
  return dynamic_cast<NorthApp *>(app.get());
}

StrategyApp *ApiApp::getStrategyApp() {
  auto app = appmgr->GetAppByName("strategy");
  if (app == nullptr) {
    return nullptr;
  }
  return dynamic_cast<StrategyApp *>(app.get());
}

TsdbApp *ApiApp::getTsdbApp() {
  auto app = appmgr->GetAppByName("tsdb");
  if (app == nullptr) {
    return nullptr;
  }
  return dynamic_cast<TsdbApp *>(app.get());
}

EventApp *ApiApp::getEventApp() {
  auto app = appmgr->GetAppByName("event");
  if (app == nullptr) {
    return nullptr;
  }
  return dynamic_cast<EventApp *>(app.get());
}

void ApiApp::sendOK(const handy::HttpConnPtr &conn, const std::string &resp_data) {
  try {
    // 构造HTTP返回包
    ApiResponse res = {"00", "success"};

    // 避免不必要的内存复制
    conn.getResponse().body = handy::Slice(xpack::json::encode(res));
    conn.sendResponse();
    // counter_map_["success"]->Increment();
  } catch (...) {
    Error("api send response err:{}", conn.getRequest().uri);
  }
}

  void ApiApp::sendOK2(const handy::HttpConnPtr &conn,
                       const std::string &resp_data) {
    try {
      if (resp_data.size() - 2 <= 0) {
        conn.getResponse().body = "{\"error_code\":\"00\",\"error_msg\":\"success\"}";
        conn.sendResponse();
        return;
      }
      //避免不必要的内存复制
      conn.getResponse().body =
          "{\"error_code\":\"00\",\"error_msg\":\"success\"," +
          resp_data.substr(1, resp_data.size() - 2) + "}";
      conn.sendResponse();
      // counter_map_["success"]->Increment();
  } catch (...) {
    Error("api send response err:{}", conn.getRequest().uri);
  }
}

void ApiApp::sendOK3(const handy::HttpConnPtr &conn, const std::string &resp_data) {
  try {
    // 避免不必要的内存复制
    conn.getResponse().body = resp_data;
    conn.sendResponse();
    // counter_map_["success"]->Increment();
  } catch (...) {
    Error("api send response err:{}", conn.getRequest().uri);
  }
}

void ApiApp::sendOK4(const handy::HttpConnPtr &conn, const std::string &resp_data) {
  try {
    // 避免不必要的内存复制
    conn.getResponse().body = "{\"data\":" + resp_data + ",\"error_code\":\"00\",\"error_msg\":\"success\"}";
    conn.sendResponse();
    // counter_map_["success"]->Increment();
  } catch (...) {
    Error("api send response err:{}", conn.getRequest().uri);
  }
}

void ApiApp::sendERROR(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg) {
  std::string uri = conn.getRequest().uri;
  try {
    Error("api uri:{} errcode:{} errmgs:{}", uri, ret, err_msg);
    if (ret == REGISTERED_ERROR) {
      conn.getResponse().setStatus(404, "Not Found");
      // counter_map_["not_found"]->Increment();
    } else if (ret == UNKNOW_ERROR) {
      conn.getResponse().setStatus(500, "Internal Server Error");
      // counter_map_["internal_error"]->Increment();
    } else if (ret == PARAMS_ERROR) {
      conn.getResponse().setStatus(400, "Bad Request");
      // counter_map_["bad_request"]->Increment();
    } else if (ret == NOT_EXIST_ERROR) {
      conn.getResponse().setStatus(204, "No Content");
      // counter_map_["no_content"]->Increment();
    } else if (ret == PRAMAS_TIMELIMIT_ERROR) {
      conn.getResponse().setStatus(400, "params time-begin or time-end is out of limit");
      // counter_map_["bad_request"]->Increment();
    } else if (ret == PRAMAS_SPOTSIZE_ERROR) {
      conn.getResponse().setStatus(400, "params resource_id size is out of limit or dosen't exist");
      // counter_map_["bad_request"]->Increment();
    } else if (ret == ENGINE_EIXT_ERROR) {
      conn.getResponse().setStatus(400, "TsdbEngine NULL");
      // counter_map_["bad_request"]->Increment();
    } else if (ret == PRAMAS_TIMESEQUENCE_ERROR) {
      conn.getResponse().setStatus(400, "TsdbEngine Search failed");
      // counter_map_["bad_request"]->Increment();
    } else {
      // 构造HTTP返回包
      ApiResponse res = {std::to_string(ret), err_msg};

      // 避免不必要的内存复制
      conn.getResponse().body = handy::Slice(xpack::json::encode(res));
      // counter_map_["not_define"]->Increment();
    }
    conn.sendResponse();
  } catch (...) {
    Error("api send response err:{}", uri);
  }
}

void ApiApp::sendERROR1(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg) {
  std::string uri = conn.getRequest().uri;
  try {
    Error("sendERROR1 api uri:{} errcode:{} errmgs:{}", uri, ret, err_msg);
    if (ret == REGISTERED_ERROR) {
      conn.getResponse().setStatus(404, "Not Found");
    } else if (ret == UNKNOW_ERROR) {
      conn.getResponse().setStatus(500, "Internal Server Error");
    } else if (ret == PARAMS_ERROR) {
      conn.getResponse().setStatus(400, "Bad Request");
    } else if (ret == NOT_EXIST_ERROR) {
      conn.getResponse().setStatus(204, "No Content");
    } else {
      // 错误码转换，兼容之前的返回逻辑，需要增加字段code和error,原来的定义是proto,暂时写死
      int code = 0;
      switch (ret) {
        case APP_START_ERROR:
        case PARAMS_ERROR:
        case NORTH_REQUEST_ERROR:
        case NORTH_UPD_NO_TF_CARD_ERROR:
          code = 9;  // FAILED_PRECONDITION
          break;
        default:
          code = ret;
          break;
      }
      // 构造HTTP返回包
      ApiResponseOld res = {std::to_string(ret), err_msg, "", code, err_msg};

      // 避免不必要的内存复制
      conn.getResponse().body = handy::Slice(xpack::json::encode(res));
    }
    conn.sendResponse();
  } catch (...) {
    Error("sendERROR1 api send response err:{}", uri);
  }
}

void ApiApp::sendERROR2(const handy::HttpConnPtr &conn, const std::string &resp_data, int ret, const std::string &err_msg) {
  try {
    // 避免不必要的内存复制
    conn.getResponse().body = "{\"data\":" + resp_data + ",\"error_code\":" + std::to_string(ret) + ",\"error_msg\":\"" + err_msg + "\"}";
    conn.sendResponse();
    // counter_map_["success"]->Increment();
  } catch (...) {
    Error("api send response err:{}", conn.getRequest().uri);
  }
}

// 文件导入，规则更新
void ApiApp::PostUpdateRuleFile(const handy::HttpConnPtr &conn) {
  auto req = conn.getRequest();
  auto option = req.args.find("option");
  if (option == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 检查业务服务是否正常起来
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  std::string strBak;
  std::string strNew;
  auto path = app->GetRulePath();
  xbrother::util::MakePath(path);

  // 构造业务接口请求参数
  FileReq fileReq;
  Empty fileResp;
  fileReq.set_action("import");
  fileReq.set_option(option->second);

  if (option->second == "alarm") {
    strNew = path + "/alarm.tar";
    strBak = path + "/alarm-bak.tar";
  } else if (option->second == "compress") {
    strNew = path + "/compress.tar";
    strBak = path + "/compress-bak.tar";
  } else {
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  if (conn.getRequest().getBody().toString().empty()) {
    sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
    return;
  }

  // 先备份
  if (xbrother::util::FileExist(strNew)) {
    std::string strNewToBak = "mv " + strNew + " " + strBak;
    system(strNewToBak.c_str());
  }

  int ret = -1;
  // 直接将二进制流写入文件
  handy::file::writeContent(strNew, conn.getRequest().getBody().toString());
  // 通知App更新
  if (option->second == "alarm") {
    ret = app->PostUpdateRules(&fileReq, &fileResp);
  } else if (option->second == "compress") {
    ret = app->PostUpdateCompress(&fileReq, &fileResp);
  }

  // 失败则回复失败并且还原
  if (ret != SUCCESS_X) {
    if (xbrother::util::FileExist(strBak)) {
      std::string strBakToNew = "mv " + strBak + " " + strNew;
      system(strBakToNew.c_str());
    } else {
      std::string strRm = "rm " + strNew;
      system(strRm.c_str());
    }
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则删除备份
  if (xbrother::util::FileExist(strBak)) {
    std::string strRemove = "rm -f " + strBak;
    system(strRemove.c_str());
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(fileResp, &json);
  sendOK(conn, json);
}
// 文件导出，获取规则文件
void ApiApp::GetRuleFile(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  auto req = conn.getRequest();
  auto option = req.args.find("option");
  if (option == req.args.end()) {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  // 构造业务接口请求参数
  FileReq fileReq;
  fileReq.set_action("export");
  fileReq.set_option(option->second);

  FileResp fileResp;
  // 检查业务服务是否正常起来
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }
  auto path = app->GetRulePath();
  if (option->second == "alarm") {
    path += "/alarm.tar";
    auto ruleData = fileResp.mutable_file_path();
    ruleData->set_data(path);
  } else if (option->second == "compress") {
    path += "/compress.tar";
    auto ruleData = fileResp.mutable_file_path();
    ruleData->set_data(path);
    // fileResp.set_data(path);
  } else {
    sendERROR(conn, PARAMS_ERROR, "");
    return;
  }

  conn.sendFile(path);
  std::string json;
  MessageToJsonString(fileResp, &json);
  sendOK(conn, json);
}

void ApiApp::GetAlarmType(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  Empty request;
  AlarmTypeResp response;
  int ret = app->GetAlarmType(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::GetAlarmLevel(const handy::HttpConnPtr &conn) {
  // 检查业务服务是否正常起来
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  Empty request;
  AlarmLevelResp response;
  int ret = app->GetAlarmLevel(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::GetRuleSchema(const handy::HttpConnPtr &conn) {
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 调用业务接口
  Empty request;
  StringData response;
  int ret = app->GetRuleSchema(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  conn.sendFile(response.data());

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostRuleSchema(const handy::HttpConnPtr &conn) {
  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  auto path = app->GetRulePath();
  xbrother::util::MakePath(path);
  std::string newFile = path + "/ruleSchema.json";
  std::string oldFile = path + "/ruleSchema.json-bak";

  // 先备份
  if (xbrother::util::FileExist(newFile)) {
    std::string strNewToBak = "mv " + newFile + " " + oldFile;
    system(strNewToBak.c_str());
  }

  int ret = -1;
  // 直接将二进制流写入文件
  handy::file::writeContent(newFile, conn.getRequest().getBody().toString());

  // 成功则构造返回值
  Empty response;
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostEventExport(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  EventExportReq request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);

  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 调用业务接口
  EventExportResp response;
  int ret = app->PostEventExport(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  conn.sendFile(response.file_name());

  // std::string path = response.file_name().substr(0,
  // response.file_name().find_last_of("/"));
  // xbrother::util::RemovePath(path);
  // 成功则构造返回值
  // std::string json;
  // MessageToJsonString(response, &json);
  // sendOK2(conn, json);
}

void ApiApp::PostAlarmRule(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  AlarmRuleReq request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);

  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 调用业务接口
  AlarmRuleResp response;
  int ret = app->PostAlarmRule(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostCompressRule(const handy::HttpConnPtr &conn) {
  // 检查HTTP请求合法性
  AlarmRuleReq request;
  auto body = conn.getRequest().getBody();
  JsonStringToMessage(StringPiece(body.data(), body.size()), &request);

  auto app = getEventApp();
  if (app == nullptr) {
    sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
    return;
  }

  // 调用业务接口
  AlarmRuleResp response;
  int ret = app->PostCompressRule(&request, &response);

  // 失败则回复失败
  if (ret != SUCCESS_X) {
    sendERROR(conn, ret, getErrMsg(ret));
    return;
  }

  // 成功则构造返回值
  std::string json;
  MessageToJsonString(response, &json);
  sendOK2(conn, json);
}

void ApiApp::PostSystemExit(const handy::HttpConnPtr &conn) {
  pid_t pid = getpid();
  int ret = kill(pid, SIGTERM);
  if (ret != 0) {
    sendERROR(conn, SYSTEM_EXIT_ERROR, getErrMsg(SYSTEM_EXIT_ERROR));
    return;
  }

  // 成功则构造返回值
  std::string json;
  sendOK(conn, json);
}

IApp *CreateApp() { return ApiApp::GetInstance(); }

}  // namespace xboard
}  // namespace xbrother
