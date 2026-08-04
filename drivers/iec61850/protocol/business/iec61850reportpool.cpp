//
// Created by QT-20210609 on 2022/4/19.
//

#include "iec61850reportpool.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <config/collect_config.h>

#include <algorithm>
#include <chrono>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "board.h"
#include "iec61850_client.h"
#include "iec61850model.h"
#include "spot_value_manager.h"
using defer = std::shared_ptr<void>;

IEC61850reportpool::IEC61850reportpool(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  this->instance = model->instance;
  this->timezone = model->timezone_;
  this->createDefaultRCB = false;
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
  watchState_ = ReportWatchState::Suspended;  //业务退出，暂停锁死检测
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
  //报告一到即用本地单调时钟刷新收报时间（无报告超时检测依据），
  //不依赖报告内时间戳，设备时钟错误不影响判断
  reportcontroller->lastRecieveSteadyMs.store(IEC61850reportpool::getSteadyMs());
  auto temModel = reportcontroller->model.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  if (iec61850_board == nullptr) return;
  uint reportIndex = 0;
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
  if (entryid != nullptr) {
    reportcontroller->entryID = entryid;
  }

  int64_t unixTime;  // ms
  int64_t unixTime_report = 0;
  Quality valueQuality = 0;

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

int64_t IEC61850reportpool::getSteadyMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void IEC61850reportpool::ReportLockWatch() {
  int64_t now = getSteadyMs();

  //从维护期/停采/断链等挂起状态恢复：重新开始计时
  if (watchState_ == ReportWatchState::Suspended) {
    watchBaseSteadyMs = now;
    lastRecoverTrySteadyMs = 0;
    watchState_ = ReportWatchState::Watching;
    return;
  }

  //多个 RCB 取最近收报时间的最大值：任意一组报告仍有数据即认为设备未整体停报
  int64_t latest = 0;
  for (auto& par : Pool) {
    int64_t t = par.second->lastRecieveSteadyMs.load();
    if (t > latest) latest = t;
  }
  //从未收到报告时以订阅/恢复时刻起算，避免设备本就无数据导致立即误报
  int64_t base = std::max(latest, watchBaseSteadyMs);
  int64_t idle = now - base;

  std::string rid;
  {
    auto temModel = model.lock();
    if (temModel != nullptr) {
      auto temBoard = temModel->board.lock();
      if (temBoard != nullptr) rid = temBoard->board_info_->resource_id;
    }
  }

  switch (watchState_) {
    case ReportWatchState::Watching:
      if (idle > lockTimeoutMs_) {
        //边沿触发，告警只在首次进入锁死状态时推送一次
        alarmAtSteadyMs = now;
        lastRecoverTrySteadyMs = now;
        watchState_ = ReportWatchState::Alarmed;
        Error(
            "IEC61850 report lockup: board {} no report for {} ms (threshold "
            "{} ms), rcb count {}",
            rid, idle, lockTimeoutMs_, Pool.size());
      }
      break;
    case ReportWatchState::Alarmed:
    case ReportWatchState::Recovering:
      //收到锁死之后的新报告即恢复正常
      if (latest > alarmAtSteadyMs) {
        watchState_ = ReportWatchState::Watching;
        watchBaseSteadyMs = latest;
        Info("IEC61850 report lockup recovered: board {} report resumed", rid);
        break;
      }
      //按激活间隔重订阅报告（Disable/StartRCB/Install），并由周期 GI 激发数据；
      //不调用 virDevInterrupt()，板卡状态保持不变，后续恢复流程可继续运行
      if (now - lastRecoverTrySteadyMs > recoverIntervalMs_) {
        lastRecoverTrySteadyMs = now;
        Info("IEC61850 report lockup: board {} try re-enable report subscription", rid);
        setEnableStatus(false);
        if (checkReport()) {
          watchState_ = ReportWatchState::Recovering;  //重订阅成功，等待新报告
        } else {
          watchState_ = ReportWatchState::Alarmed;  //重订阅失败，等待下个激活间隔
        }
      }
      break;
    default:
      break;
  }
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

  // 维护期（UpdateBoard/DelBoard 进行中）跳过本轮采集与状态推送，
  // 避免连接重建窗口期向上层误报"通信中断"测点
  if (this->IsBoardInMaintenance()) {
    watchState_ = ReportWatchState::Suspended;  //暂停锁死检测，恢复后重新计时
    return false;
  }

  if (this->getBoardStatus() == XbrotherStatus::StopCollect) {
    watchState_ = ReportWatchState::Suspended;
    PushCommunicationError(XbrotherStatus::StopCollect);
    setEnableStatus(false);
    res = false;
    return false;
  }
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    watchState_ = ReportWatchState::Suspended;
    Error("IEC61850 status CommunicationError");
    PushCommunicationError(XbrotherStatus::CommunicationError);
    setEnableStatus(false);
    res = false;
    return false;
  }

  if (!isRun()) {
    //报告业务起不来可能连接未断读取所有rcb失败
    watchState_ = ReportWatchState::Suspended;
    PushCommunicationError(XbrotherStatus::CommunicationError);
    Error("IEC61850 Run abnormal");
    return false;
  }

  auto temModel = model.lock();
  if (temModel == nullptr) {
    Error("model is null");
    res = false;
    return false;
  }

  if (!temModel->conn->available()) {
    //真实通信中断由既有链路处理，锁死检测挂起并重置计时起点
    watchState_ = ReportWatchState::Suspended;
    PushCommunicationError(XbrotherStatus::CommunicationError);
    Error("available failure abnormal");
    res = false;
    toBeRestore = true;
    return false;
  }
  if (toBeRestore) {
    toBeRestore = false;
    //连接恢复：锁死检测重新开始计时
    watchState_ = ReportWatchState::Suspended;
    PushCommunicationNormal(XbrotherStatus::Normal);
  }
  //总召
  int64_t giTimeNow = IEC61850reportpool::getMillisecondTimeNow();
  if (giTimeNow - lastGiTime > gi_interval_ms) {
    lastGiTime = giTimeNow;
   this->GIALL();
  }
  //无报告超时检测：连接正常、报告业务在跑时才监视
  if (lockDetectEnable_) {
    ReportLockWatch();
  }
  Debug("report end collect");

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
  }
  return flag;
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
  if (absl::SimpleAtoi(giInterval, &intGiInterval))
    reportpool->gi_interval_ms = intGiInterval;

  reportpool->interval_ms = iec61850Board->board_info_->limit_interval;

  //无报告超时检测（报告锁死检测）配置
  std::string lockDetect = std::string(protocolParams["reportLockDetect"]);
  if (lockDetect.empty())
    lockDetect = std::string(transferParams["reportLockDetect"]);
  if (lockDetect == "false") {
    reportpool->lockDetectEnable_ = false;
  }
  std::string lockTimeout = std::string(protocolParams["reportLockTimeoutMs"]);
  if (lockTimeout.empty())
    lockTimeout = std::string(transferParams["reportLockTimeoutMs"]);
  int64_t intLockTimeout = 0;
  if (absl::SimpleAtoi(lockTimeout, &intLockTimeout) && intLockTimeout > 0) {
    reportpool->lockTimeoutMs_ = intLockTimeout;
  }
  std::string recoverInterval =
      std::string(protocolParams["reportRecoverIntervalMs"]);
  if (recoverInterval.empty())
    recoverInterval = std::string(transferParams["reportRecoverIntervalMs"]);
  int64_t intRecoverInterval = 0;
  if (absl::SimpleAtoi(recoverInterval, &intRecoverInterval) &&
      intRecoverInterval > 0) {
    reportpool->recoverIntervalMs_ = intRecoverInterval;
  }
  //阈值下限保护：不小于3个总召周期，避免总召周期大于阈值造成必然误报
  reportpool->lockTimeoutMs_ = std::max<int64_t>(
      reportpool->lockTimeoutMs_, 3 * (int64_t)reportpool->gi_interval_ms);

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