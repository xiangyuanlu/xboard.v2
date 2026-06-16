//
// Created by QT-20210609 on 2022/4/19.
//

#include "iec61850reportpool.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <config/collect_config.h>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "board.h"
#include "iec61850_client.h"
#include "iec61850model.h"
#include "spot_value_manager.h"
#include "mms_value.h"
#include "third_party/libiec61850-1.5/src/iec61850/inc/iec61850_client.h"
using defer = std::shared_ptr<void>;

IEC61850reportpool::IEC61850reportpool(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  this->instance = model->instance;
  this->timezone = model->timezone_;
  this->createDefaultRCB = false;
  this->baselineMs_ = getMillisecondTimeNow(); // 看门狗基准(连接/使能/恢复后重置)
}

bool IEC61850reportpool::start() {
  if (isRun()) {
    return false;
  }
  std::lock_guard<std::mutex> guard(runMutex);
  lastTime = 0;
  auto temBoard = model.lock()->board.lock();
  if (temBoard == nullptr) {
    Error("board {} is null");
    return false;
  }
  //装载报告和测点
  if (this->Pool.empty()) {
    auto iec61850board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
    for (auto& reportItem : iec61850board->reportMap) {
      auto reportref = reportItem.first;
      if (reportItem.second.empty()) continue;
      std::string rptID = reportItem.second.front()->rptID;
      AddReportFromRef(reportref, rptID);
    }
  }

  return checkReport();
}

bool IEC61850reportpool::exit() {
  std::cout << "exit report pool" << std::endl;
  {
    std::lock_guard<std::mutex> guard(runMutex);
    run = false;
  }
  setEnableStatus(false);
  lastTime = 0;
  return true;
}

IedClientError IEC61850reportpool::AddReportFromRef(std::string& ref, const std::string& rptId) {
  if (Pool.find(ref) != Pool.end()) {  //找到已有
    return IED_ERROR_OK;
  }
  auto temModel = model.lock();
  if (temModel != nullptr) {
    auto report = std::make_shared<ReportController>(ref, createDefaultRCB, temModel);
    report->rptID = rptId;
    this->Pool[ref] = report;
    return IED_ERROR_OK;
  } else
    return IED_ERROR_UNKNOWN;
}

IEC61850reportpool::~IEC61850reportpool() {}

IedClientError IEC61850reportpool::EnableAll() {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second->Enable();
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

IedClientError IEC61850reportpool::GIALL() {
  IedClientError error;
  auto temBoard = model.lock()->board.lock();
  if (temBoard == nullptr) {
    Error("board is null");
    return IED_ERROR_UNKNOWN;
  }
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    // 重试3次
    int retryCount = 0;
    do {
      error = iter->second->GI();
      if (error == IED_ERROR_OK) {
        break; // 成功，退出重试循环
      }
      
      retryCount++;
      if (retryCount < 3) {
        // 等待一小段时间后重试
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    } while (retryCount < 3);

    if (error != IED_ERROR_OK) {
      std::cout << "gi err = " << error << std::endl;
      Error("IEC61850:Board {}   report {} GI err  {}", temBoard->board_info_->resource_id, iter->second->ref, error);
      PushCommunicationError(iter->second->refwithoutinstance, XbrotherStatus::CommunicationError);
      GiErrCount++;
      //总召失败超过5次将该报告使能状态置为false，由自检函数重新使能
      if (GiErrCount >= 5) {
        iter->second->enableStatus = false;
        GiErrCount = 0;
        //自检
        checkReport();

        Info("GI error 5 counts,restart enable");
      }
    }
  }
  return IED_ERROR_OK;
}

IedClientError IEC61850reportpool::InstallAll(ReportCallbackFunction Func,
                                              void* parameter) {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second->Install(Func, parameter);
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

bool IEC61850reportpool::isRun() {
  std::lock_guard<std::mutex> guard(runMutex);
  return run;
}

void reportCallbackFunction(void* parameter, ClientReport report) {
  auto reportcontroller = (ReportController*)parameter;
  auto temModel = reportcontroller->model.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  if (iec61850_board == nullptr) return;

  //创建一个当前时间当作采集时间而非数据时间
  int64_t timeNow = IEC61850reportpool::getMillisecondTimeNow();
  std::vector<std::shared_ptr<iec61850ReadSpot>> spotList;
  {
    std::lock_guard<std::mutex> lg(iec61850_board->reportMap_mu);
    spotList =
        iec61850_board->reportMap.at(reportcontroller->refwithoutinstance);
  }

  MmsValue* dataSetValues = ClientReport_getDataSetValues(report);
  MmsValue* entryid = ClientReport_getEntryId(report);
  // 锁死看门狗：本次回调触发即代表服务端有数据上送，刷新本地墙钟
  if (dataSetValues != nullptr)
  {
    reportcontroller->lastLocalRecvMs.store(IEC61850reportpool::getMillisecondTimeNow());
    // 重入安全:本回调由 libiec61850 接收线程触发,严禁在此对同一连接发起同步读。
    // 仅置位,由 collect 线程异步执行探活点发现(见方案 3.2/B1)。
    if (temModel->conn && !temModel->conn->probeReady_.load())
    {
      temModel->conn->needDiscover_.store(true);
    }
  }
  if (entryid != nullptr) {
    reportcontroller->entryID = entryid;
  }

  int64_t unixTime;  // ms
  int64_t unixTime_report = 0;
  Quality valueQuality = 0;
  uint reportIndex = 0;

  if (ClientReport_hasTimestamp(report)) {
    unixTime_report = ClientReport_getTimestamp(report);
    unixTime_report -= 8 * 60 * 60 * 1000;
    if (!temModel->timezone_.empty())
      unixTime_report += std::stoi(temModel->timezone_) * 60 * 60 * 1000;
    reportcontroller->lastRecieve = unixTime_report;
  }

  std::vector<SpotValue> valList;
  if (!dataSetValues) {
    return;
  }

  for (uint i = 0; i < spotList.size(); i++) {
    auto& spotinfo = spotList[i];
    //解析层次为空跳过解析
    if (spotinfo->valueIndex.empty()) continue;
    auto datasetIndex = std::stoi(spotinfo->valueIndex[0]);

    char valBuffer[500];
    snprintf(valBuffer, sizeof(valBuffer), "no value");
    MmsValue* rawValue = MmsValue_getElement(dataSetValues, datasetIndex);
    if (rawValue) {
      std::string val_str = "";
      MmsValue* value = rawValue;
      MmsValue* val_t = nullptr;
      MmsValue* val_quality = nullptr;

      if (spotinfo->valueType != ValueType::unKnownType) {
        // 解值层次
        for (uint i = 1; i < spotinfo->valueIndex.size(); i++) {
          if (i == spotinfo->valueIndex.size() - 1) {
            val_t = MmsValue_getElement(
                value, std::atoi(spotinfo->valueIndex[i].c_str()) + 2);
            val_quality = MmsValue_getElement(value, std::atoi(spotinfo->valueIndex[i].c_str()) + 1);
          }
          value = MmsValue_getElement(
              value, std::atoi(spotinfo->valueIndex[i].c_str()));
          if (value == nullptr) break;
        }

        if (value == nullptr) {
          Debug("board  {} resourceid {}  ref {} :failed to deal with level",
                iec61850_board->board_info_->resource_id, spotinfo->resource_id,
                spotinfo->ref);
          continue;
        }

        //解时间层次
        for (uint i = 1; i < spotinfo->timestampIndex.size(); i++) {
          val_t = MmsValue_getElement(
              val_t, std::atoi(spotinfo->timestampIndex[i].c_str()));
          if (val_t == nullptr) break;
        }

        //解品质层次
        for (uint i = 1; i < spotinfo->qualityIndex.size(); i++) {
          val_quality = MmsValue_getElement(
              val_quality, std::atoi(spotinfo->qualityIndex[i].c_str()));
          if (val_quality == nullptr) break;
        }

        //设置时间
        if (val_t != nullptr && MmsValue_getType(val_t) == MMS_UTC_TIME) {
          unixTime = MmsValue_getUtcTimeInMs(val_t);
          if (unixTime == 0)
            unixTime = unixTime_report;
          else if (unixTime != 0 && !temModel->timezone_.empty()) {
            unixTime -= 8 * 60 * 60 * 1000;
            unixTime += std::stoi(temModel->timezone_) * 60 * 60 * 1000;
            reportcontroller->lastRecieve = unixTime;
          }
        } else {
          unixTime = unixTime_report;
        }
        //获取品质
        if (val_quality != nullptr && MmsValue_getType(val_quality) == MMS_BIT_STRING) {
          valueQuality = Quality_fromMmsValue(val_quality);
        }
        //解析数据
        std::variant<int64_t, double, std::string> result;
        MmsvalueToString(temBoard, *spotinfo, value, result);
        spotinfo->lastValue_ = result;
        switch (result.index()) {
          case 0:
            val_str = std::to_string(std::get<0>(result));
            break;
          case 1:
            val_str = std::to_string(std::get<1>(result));
            break;
          case 2:
            val_str = std::get<2>(result);
            break;
        }
        SpotValue temSpot(spotinfo->standard_id, spotinfo->id, spotinfo->resource_id, val_str,
                          XbrotherStatus::Normal, timeNow / 1000, 0, unixTime);
        temSpot.collect_ms = timeNow;
        //设置品质和标签
        setSpotQuality(temSpot, valueQuality);

        SpotValueManager::Instance().SetResourceIdToUnit(spotinfo->resource_id, spotinfo->unit);
        valList.emplace_back(temSpot);
        uint id = spotinfo->id;
        reportIndex = iec61850_board->refReadLocSpotMap[spotinfo->id];
        if (reportIndex < iec61850_board->reportValues.size()) {
          iec61850_board->reportValues[reportIndex]->value = val_str;
          iec61850_board->reportValues[reportIndex]->status = XbrotherStatus::Normal;
          iec61850_board->reportValues[reportIndex]->timestamp = timeNow / 1000;
          iec61850_board->reportValues[reportIndex]->time_ms = unixTime;
          iec61850_board->reportValues[reportIndex]->collect_ms = timeNow;
        }
      }
    }
  }
  SpotValue brdVal;
  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = XbrotherStatus::Normal;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);
  SpotValueManager::Instance().AddValue(brdVal, valList);
}

void IEC61850reportpool::PushCommunicationError(enum XbrotherStatus status) {

  SpotValue brdVal;
  auto temBoard = this->model.lock()->board.lock();
  if (temBoard == nullptr) return;
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  if (iec61850_board == nullptr) return;

  //创建一个当前时间当作采集时间
  int64_t timeNow = IEC61850reportpool::getMillisecondTimeNow();
  std::string collectRule;
  CollectConfig::Instance().ConfigGet("collect_rule", collectRule);

  std::vector<SpotValue> val_vector;
  XbrotherValueQuality valueQuality = XbrotherValueQuality::Invaild;

  for (auto& spot : iec61850_board->reportValues) {
    spot->status = status;
    std::string result = "0";
    //第一次采集就失败
    if (spot->time_ms == 0) {
      spot->value = "0";
      if (collectRule == "new") {
        result = spot->value;
      }
    } else {
      if (collectRule == "new") {
        result = spot->value;
        valueQuality = XbrotherValueQuality::OldData;
      }
      if (status == XbrotherStatus::StopCollect)
        timeNow = spot->collect_ms;
    }
    SpotValue temValue(spot->standard_id, spot->id, spot->resource_id, result, status, spot->timestamp, valueQuality, spot->time_ms);
    temValue.collect_ms = timeNow;
    val_vector.emplace_back(temValue);
  }

  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = status;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);

  SpotValueManager::Instance().AddValue(brdVal, val_vector);
}

void IEC61850reportpool::PushCommunicationError(const std::string& report, enum XbrotherStatus status) {
  SpotValue brdVal;
  auto temBoard = this->model.lock()->board.lock();
  if (temBoard == nullptr) return;
  auto iec61850Board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  if (iec61850Board == nullptr) return;

  //创建一个当前时间当作采集时间
  int64_t timeNow = IEC61850reportpool::getMillisecondTimeNow();
  std::string collectRule;
  CollectConfig::Instance().ConfigGet("collect_rule", collectRule);

  std::vector<SpotValue> valVector;
  XbrotherValueQuality valueQuality = XbrotherValueQuality::Invaild;
  if (collectRule == "new") {
    valueQuality = XbrotherValueQuality::OldData;
  }

  if (!iec61850Board->reportMap.count(report))
    return;
  for (auto spotinfo : iec61850Board->reportMap[report]) {
    uint32_t reportIndex = iec61850Board->refReadLocSpotMap[spotinfo->id];
    if (reportIndex >= iec61850Board->reportValues.size())
      continue;
    auto& spot = iec61850Board->reportValues[reportIndex];
    spot->status = status;
    std::string result = "0";
    //第一次采集就失败
    if (spot->time_ms == 0) {
      spot->value = "0";
      if (collectRule == "new") {
        result = spot->value;
      }
    } else {
      if (collectRule == "new") {
        result = spot->value;
        valueQuality = XbrotherValueQuality::OldData;
      }
      if (status == XbrotherStatus::StopCollect)
        timeNow = spot->collect_ms;
    }
    SpotValueManager::Instance().SetResourceIdToUnit(spot->resource_id, spotinfo->unit);
    SpotValue temValue(spot->standard_id, spot->id, spot->resource_id, result, status, spot->timestamp, valueQuality, spot->time_ms);
    temValue.collect_ms = timeNow;
    valVector.emplace_back(temValue);
  }

  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = status;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);

  SpotValueManager::Instance().AddValue(brdVal, valVector);
}

void IEC61850reportpool::PushCommunicationNormal(enum XbrotherStatus status) {
  SpotValue brdVal;
  auto temBoard = this->model.lock()->board.lock();
  if (temBoard == nullptr) return;
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  if (iec61850_board == nullptr) return;

  //创建一个当前时间当作采集时间
  int64_t timeNow = IEC61850reportpool::getMillisecondTimeNow();
  std::string collectRule;
  CollectConfig::Instance().ConfigGet("collect_rule", collectRule);

  std::vector<SpotValue> val_vector;
  XbrotherValueQuality valueQuality = XbrotherValueQuality::Invaild;

  for (auto& spot : iec61850_board->reportValues) {
    spot->status = status;
    std::string result = "0";
    //第一次采集就失败
    if (spot->time_ms == 0) {
      spot->value = "0";
      if (collectRule == "new") {
        result = spot->value;
      }
    } else {
      if (collectRule == "new") {
        result = spot->value;
        valueQuality = XbrotherValueQuality::OldData;
      }
      if (status == XbrotherStatus::StopCollect)
        timeNow = spot->collect_ms;
    }
    SpotValue temValue(spot->standard_id, spot->id, spot->resource_id, result, XbrotherStatus::Normal, spot->timestamp, valueQuality, spot->time_ms);
    temValue.collect_ms = timeNow;
    val_vector.emplace_back(temValue);
  }

  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = XbrotherStatus::Normal;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);

  SpotValueManager::Instance().AddValue(brdVal, val_vector);
}

int64_t IEC61850reportpool::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>
      tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

bool IEC61850reportpool::restart() {
  Info("restart report pool");
  return start();
}

bool IEC61850reportpool::collect() {
  bool res = true;
  defer _{nullptr, [&](...) {
            if (!res) {
              std::lock_guard<std::mutex> guard(this->runMutex);
              this->run = false;
            }
          }};
  int64_t timeNow = IEC61850reportpool::getMillisecondTimeNow();
  if (timeNow - lastTime < interval_ms) return false;
  lastTime = timeNow;

  if (this->getBoardStatus() == XbrotherStatus::StopCollect) {
    PushCommunicationError(XbrotherStatus::StopCollect);
    setEnableStatus(false);
    res = false;
    return false;
  }
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    PushCommunicationError(XbrotherStatus::CommunicationError);
    setEnableStatus(false);
    res = false;
    return false;
  }

  if (!isRun()) {
    //报告业务起不来可能连接未断读取所有rcb失败
    PushCommunicationError(XbrotherStatus::CommunicationError);
    return false;
  }

  auto temModel = model.lock();
  if (temModel == nullptr) {
    Error("model is null");
    res = false;
    return false;
  }

  if (!temModel->conn->available()) {
    PushCommunicationError(XbrotherStatus::CommunicationError);
    res = false;
    toBeRestore = true;
    return false;
  }
  if (toBeRestore) {
    toBeRestore = false;
    PushCommunicationNormal(XbrotherStatus::Normal);
  }

  // 探活点发现:由报告回调置位,在 collect 线程(本线程)执行同步读,避免回调线程重入
  if (temModel->conn->needDiscover_.load() && !temModel->conn->probeReady_.load()) {
      temModel->conn->needDiscover_.store(false);
      DiscoverProbeObject(temModel);
  }
  
  DetectAndHandleLock(); // 锁死检测/激活/告警(评估上一周期收报新鲜
  
  if (timeNow - lastGiTime > gi_interval_ms) {
    lastGiTime = timeNow;
    //总召
    this->GIALL();
  }
  return true;
}

void IEC61850reportpool::setEnableStatus(bool status) {
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    iter->second->enableStatus = status;
  }
}

bool IEC61850reportpool::checkReport() {
  bool flag = false;
  {
    if (Pool.empty())
      return false;
    for (auto& par : Pool) {
      auto& report = par.second;
      //已被使能的则跳过
      if (report->enableStatus) {
        flag = true;
        continue;
      }
      IedClientError error;
      error = report->StartRCB();
      if (error == IED_ERROR_OK) {
        flag = true;
        report->Install(reportCallbackFunction, report.get());
      }
    }
    run = flag;
    if(flag)
    {
      baselineMs_ = getMillisecondTimeNow(); // 重新使能成功,给足超时窗口
    }
  }
  return flag;
}

int64_t IEC61850reportpool::MaxLocalRecvMs() {
    int64_t maxMs = baselineMs_;
    for (auto& par : Pool)
    {
      int64_t t = par.second->lastLocalRecvMs.load();
      if (t > maxMs) 
      {
        maxMs = t;
      }
    }
    return maxMs;
  }
  
bool IEC61850reportpool::DetectAndHandleLock()
{
  auto temModel = model.lock();
  if (!temModel || !temModel->conn)
  {
    return false;
  }

  auto temBoard = temModel->board.lock();
  if (!temBoard)
  {
    return false;
  }

  if (!temModel->conn->available() || !isRun())
  {
    baselineMs_ = getMillisecondTimeNow(); // 非判定态持续重置基准,避免假阳
    return false;
  }

  int64_t now = getMillisecondTimeNow();
  int64_t stale = now - MaxLocalRecvMs();
  if (stale <= (int64_t)lockTimeoutMs)
  {
    if (lockAlarmed_)
    {
      // 数据已恢复,复位告警(不动 status_,避免 collect 自锁,见 0.1 修正 4)
      lockAlarmed_ = false;
      Info("board {} server lock released, data resumed",
           temBoard->board_info_->resource_id);
      // 数据回来后 reportCallbackFunction 已推 Normal 测点值,无需显式推 Normal
      return false;
    }
  }

  // 疑似锁死
  Warn("board {} SUSPECTED SERVER LOCK: no report data for {} ms (timeout {} ms)",
    temBoard->board_info_->resource_id, stale, lockTimeoutMs);

  // 1) 告警:用既有通道推通信异常(板值+测点 OldData),仅状态变化时推一次
  //    切勿调用 virDevInterrupt():会把 status_ 置 CommunicationError,
  //    导致下一周期 collect() 提前 return,DetectAndHandleLock 再也进不来    
  if (!lockAlarmed_)
  {
    lockAlarmed_ = true;
    PushCommunicationError(XbrotherStatus::CommunicationError);
  }

  // 2) 激活:对探活点下发一次 ReadObject(复现 IEDScout 解锁),受最小激活间隔约束
  if (lockActivate && (now - lastActivateMs_ >= (int64_t)lockMinActivateMs))
  {
    lastActivateMs_ = now;
    if (!temModel->conn->probeReady_.load())
    {
      DiscoverProbeObject(temModel); // 仍未就绪时再尝试发现一次
    }
    IedClientError err = temModel->conn->SafeProbeRead();
    Info("board {} activation read result {}",
         temBoard->board_info_->resource_id, (int)err);

    // 3) 已订阅标志清掉,重新使能并总召,等待数据恢复(下周期由 stale 判断是否真恢复)
    setEnableStatus(false);
    checkReport();
  }
  return true;
}
  
bool DiscoverProbeObject(std::shared_ptr<IEC61850Model> model)
{
  if (!model || !model->conn)
  {
    return false;
  }
  auto board = std::dynamic_pointer_cast<IEC61850Board>(model->board.lock());
  if (!board)
  {
    return false;
  }
  IedConnection conn = model->conn->GetRunningConn();
  if (conn == nullptr)
  {
    return false;
  }

  // 候选:readSpotMap 优先,其次 reportMap
  std::vector<std::pair<std::string, eFunctionalConstraint>> candidates;
  for (auto& kv : board->readSpotMap)
  {
    auto& spot = kv.second;
    if (spot && spot->fc != IEC61850_FC_NONE && !spot->ref.empty())
    {
      candidates.emplace_back(spot->ref, spot->fc);
    }
  }
  for (auto& kv : board->reportMap)
  {
    for (auto& spot : kv.second)
    {
      if (spot && spot->fc != IEC61850_FC_NONE && !spot->ref.empty())
      {
        candidates.emplace_back(spot->ref, spot->fc);
      }
    }
  }
  // (可选)candidates 为空时可在此加入模型浏览兜底,本方案第一步不实现

  // 健康时实测:第一个读通的即缓存
  std::lock_guard<std::recursive_mutex> cg(model->conn->connCallMu_);
  IedConnection_setRequestTimeout(conn, 2000);
  for (auto& [ref, fc] : candidates)
  {
    IedClientError err;
    MmsValue* v = IedConnection_readObject(conn, &err, ref.c_str(), fc);
    if (v != nullptr && err == IED_ERROR_OK)
    {
      MmsValue_delete(v);
      std::lock_guard<std::mutex> lg(model->conn->probeMu_);
      model->conn->probeRef_ = ref;
      model->conn->probeFc_ = fc;
      model->conn->probeReady_.store(true);
      Info("board {} probe object set: ref={} fc={}",
           board->board_info_->resource_id, ref, (int)fc);
      return true;
    }
    if (v) MmsValue_delete(v);
  }
  return false;
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> IEC61850reportpool::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  std::shared_ptr<IEC61850reportpool> reportpool =
      std::make_shared<IEC61850reportpool>(iec61850Board->model);
  std::map<std::string_view, std::string_view> transferParams =
      absl::StrSplit(iec61850Board->board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> protocolParams =
      absl::StrSplit(iec61850Board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::string defaultRCB;
  defaultRCB = std::string(protocolParams["createDefaultRCB"]);
  if (defaultRCB.empty())
    defaultRCB = std::string(transferParams["createDefaultRCB"]);
  if (defaultRCB == "true") {
    reportpool->createDefaultRCB = true;
  }
  std::string giInterval = std::string(protocolParams["giInterval"]);
  int intGiInterval = 0;
  //若有总召间隔参数则用总召间隔，否则使用采集间隔
  //if (absl::SimpleAtoi(giInterval, &intGiInterval))
  //  reportpool->interval_ms = intGiInterval;
  // else
    reportpool->interval_ms = iec61850Board->board_info_->limit_interval;
  //若有总召间隔参数则用总召间隔，否则使用采集间隔
  if (absl::SimpleAtoi(giInterval, &intGiInterval))
    reportpool->gi_interval_ms = intGiInterval;

  std::string lockStr = std::string(protocolParams["lockTimeoutMs"]);
  if (lockStr.empty())
  {
    // 默认:3 × max(GI 间隔, 完整性周期),下限 180s
    lockStr = std::string(transferParams["lockTimeoutMs"]);
  }

  // 锁死判定阈值的合理下限:max(GI 间隔, 60s),防止显式配置过小导致高频误报+高频激活(见方案 B7)
  uint32_t lockFloor = std::max<uint32_t>(reportpool->interval_ms, 60000);
  int lockMs = 0;
  absl::SimpleAtoi(lockStr, &lockMs);
  if (lockMs > 0)
  {
    reportpool->lockTimeoutMs = std::max<uint32_t>((uint32_t)lockMs, lockFloor);
  }
  else
  {
    // 默认:3 × max(GI 间隔, 完整性周期),下限 180s
    uint32_t base = std::max<uint32_t>(reportpool->interval_ms, RCB_INTERITY);
    reportpool->lockTimeoutMs = std::max<uint32_t>(base * 3, 180000);
  }

  // 两次激活最小间隔(ms):可配置,空或非正则回退为 lockTimeoutMs(见方案 A3)
  std::string minActStr = std::string(protocolParams["lockMinActivateMs"]);
  if (minActStr.empty())
  {
    minActStr = std::string(transferParams["lockMinActivateMs"]);
  }
  int minActMs = 0;
  if (absl::SimpleAtoi(minActStr, &minActMs) && minActMs > 0)
  {
    reportpool->lockMinActivateMs = (uint32_t)minActMs;
  }
  else
  {
    reportpool->lockMinActivateMs = reportpool->lockTimeoutMs;
  }

  std::string actStr = std::string(protocolParams["lockActivate"]);
  if (actStr.empty())
  {
    actStr = std::string(transferParams["lockActivate"]);
  }

  if (actStr == "false" || actStr == "0")
  {
    reportpool->lockActivate = false;
  } 

  // 第二步(可选):保活线程对运行网追加 ReadObject 探活,默认关闭(见方案 A1/A4)
  std::string probeReplaceStr = std::string(protocolParams["lockProbeReplace"]);
  if (probeReplaceStr.empty())
  {
    probeReplaceStr = std::string(transferParams["lockProbeReplace"]);
  }
  if ((probeReplaceStr == "true" || probeReplaceStr == "1") &&
      iec61850Board->model->conn != nullptr)
  {
    iec61850Board->model->conn->probeReplace_.store(true);
  }

  reportpool->baselineMs_ = getMillisecondTimeNow(); // 看门狗基准(连接/使能/恢复后重置)
  if (iec61850Board->model->conn->available() == false) {
    return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
        "reportPool", reportpool);
  }

  for (auto& reportItem : iec61850Board->reportMap) {
    auto reportref = reportItem.first;
    if (reportItem.second.empty()) continue;
    std::string rptID = reportItem.second.front()->rptID;
    reportpool->AddReportFromRef(reportref, rptID);
  }

  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
      "reportPool", reportpool);
}

void MmsvalueToString(std::shared_ptr<Board> board, iec61850ReadSpot& spotinfo, MmsValue* origin, std::variant<int64_t, double, std::string>& result) {
  char buffer[500];
  uint32_t bufferSize = 500;
  switch (MmsValue_getType(origin)) {
    case MMS_STRUCTURE:
    case MMS_ARRAY: {
      MmsValue_printToBuffer(origin, buffer, 500);
      result = std::string(buffer);  //这里直接把所有信息扔上来，不仅仅取数据信息
    } break;
    case MMS_BIT_STRING: {
      int size = MmsValue_getBitStringSize(origin);
      if (size > int(bufferSize)) {
        memset(buffer, 0, bufferSize);
        break;
      }
      uint64_t bufint = 0;
      for (int ii = 0; ii < size; ii++) {
        bufint = bufint * 2;
        if (MmsValue_getBitStringBit(origin, ii)) bufint += 1;
      }
      result = std::to_string(bufint);
    } break;

    case MMS_BOOLEAN: {
      bool boolValue = MmsValue_getBoolean(origin);
      result = (int64_t)boolValue;
      if (Transfunc(board, spotinfo, result)) {
        switch (result.index()) {
          case 0: {
            int64_t rV = std::get<0>(result) * spotinfo.rate;
            result = rV;
          } break;
          case 1: {
            int64_t rV = std::get<1>(result) * spotinfo.rate;
            result = rV;
          } break;
        }
      }
    } break;

    case MMS_FLOAT: {
      float floatValue = MmsValue_toFloat(origin);
      result = floatValue;
      if (Transfunc(board, spotinfo, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result) * spotinfo.rate;
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result) * spotinfo.rate;
            result = rV;
          } break;
        }
      }

    } break;

    case MMS_INTEGER: {
      int64_t intValue = MmsValue_toInt64(origin);
      result = intValue;
      if (Transfunc(board, spotinfo, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result) * spotinfo.rate;
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result) * spotinfo.rate;
            result = rV;
          } break;
        }
      }

    } break;

    case MMS_UNSIGNED: {
      uint uintValue = MmsValue_toUint32(origin);
      result = (int64_t)uintValue;
      if (Transfunc(board, spotinfo, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result) * spotinfo.rate;
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result) * spotinfo.rate;
            result = rV;
          } break;
        }
      }

    } break;
    case MMS_VISIBLE_STRING: {
      result = MmsValue_toString(origin);
    } break;
    case MMS_STRING: {
      result = MmsValue_toString(origin);
    } break;
    default:
      break;
  }
}

void setSpotQuality(SpotValue& spot, Quality& quality) {
  Validity vality = Quality_getValidity(&quality);
  switch (vality) {
    case QUALITY_VALIDITY_GOOD:
    case QUALITY_VALIDITY_RESERVED:
      spot.quality = XbrotherValueQuality::Good;
      break;
    case QUALITY_VALIDITY_INVALID:
    case QUALITY_VALIDITY_QUESTIONABLE:
      spot.quality = XbrotherValueQuality::Invaild;
      break;

    default:
      break;
  }
  if (Quality_isFlagSet(&quality, QUALITY_DETAIL_OVERFLOW) || Quality_isFlagSet(&quality, QUALITY_DETAIL_OUT_OF_RANGE)) {
    spot.quality = XbrotherValueQuality::OutOfRange;
  }
  if (Quality_isFlagSet(&quality, QUALITY_DETAIL_INCONSISTENT))
    spot.quality = XbrotherValueQuality::Inconsist;
  if (Quality_isFlagSet(&quality, QUALITY_DETAIL_OLD_DATA))
    spot.quality = XbrotherValueQuality::OldData;
  if (Quality_isFlagSet(&quality, QUALITY_DETAIL_BAD_REFERENCE) || Quality_isFlagSet(&quality, QUALITY_DETAIL_OSCILLATORY) || Quality_isFlagSet(&quality, QUALITY_DETAIL_FAILURE))
    spot.quality = XbrotherValueQuality::Invaild;
  if (Quality_isFlagSet(&quality, QUALITY_SOURCE_SUBSTITUTED))
    spot.labels = XbrotherValueLable::Substitute;
  if (Quality_isFlagSet(&quality, QUALITY_TEST))
    spot.labels = XbrotherValueLable::TestNormal;
}