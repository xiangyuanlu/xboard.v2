#include "internal/app/tsdb/tsdb_app.h"

#include <algorithm>
#include <map>
#include <sys/vfs.h>

#include "configs/config_json.h"
#include "internal/app/tsdb/tsdb_conf_db_helper.h"
#include "internal/app/tsdb/tsdb_engine_helper.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/util/valuetrans.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/os/mount.h"
#include "pkg/util/time/x_format.h"

using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::tsdb::ID2Values;
using internal::pkg::proto::tsdb::SnapValue;

namespace xbrother {
namespace xboard {

TsdbApp *TsdbApp::g_pTsdbApp = new TsdbApp;

TsdbApp::TsdbApp() : isStarted(false), startTimeStamp_(time(nullptr)), m_eventApp(nullptr) {}

TsdbApp::~TsdbApp() {}

TsdbApp *TsdbApp::GetInstance() { return g_pTsdbApp; }

int TsdbApp::Init(IAppContext *context) {
  int ret = 0;
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  //根据环境配置组合生成TSDB服务配置
  AppManager *appmgr = dynamic_cast<AppManager *>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf *appConf = appmgr->GetAppConfByName("tsdb");
  if (!appConf) {
    Error("GetAppConfByName tsdb return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<TsdbConf>(appConf->conf,
                                                         tsdb_json, cfg_);

  //获取上游的处理器
  auto app = appmgr->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  IBroker *processApp_ = dynamic_cast<IBroker *>(app.get());
  if (processApp_ == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //订阅上游处理器的测点队列
  ret = processApp_->Subscribe(&cfg_->subscribe.valueQueue, valueQueue_);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", cfg_->subscribe.valueQueue.queue,
          getErrMsg(ret));
    return ret;
  }

  //初始化TSDB配置数据库管理器
  if (SUCCESS_X !=
      (ret = TsdbConfDBHelper::GetInstance()->Init(&cfg_->confDB))) {
    Error("tsdb conf db helper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("tsdb conf db helper init success");

  //获取存储动态配置
  StorageDynamicConf dynamicConf;
  ret = getTsdbConfigFromDbOrDefault(dynamicConf);
  if (ret != SUCCESS_X) {
    Error("getTsdbConfigFromDbOrDefault failed:{}", getErrMsg(ret));
    return ret;
  }

  useLocalStroage = cfg_->storageDefault.staticConf.useLocalStorage;
  if (useLocalStroage) {
    mountPath_ = cfg_->storageDefault.staticConf.localPersistenceHeadDir;
    Info("Use local stroage path {} ",
         cfg_->storageDefault.staticConf.localPersistenceHeadDir,
         cfg_->storageDefault.staticConf.persistenceDir);
  }
  // //如果存储，就要检查TF卡是否存在，并初始化levelDB
  if (dynamicConf.storage) {
    if (!useLocalStroage) {
      //判断是否插入TF卡，并获取挂载目录
      if (!getMountDir(cfg_->storageDefault.staticConf.persistenceDevice,
                       mountPath_) ||
          mountPath_.empty()) {
        dynamicConf.storage = 0;
        ret = TsdbConfDBHelper::GetInstance()->GetConfDB()->UpdateConf(
            dynamicConf);
        if (ret != SUCCESS_X) {
          Error("no TF card, set storage to false failed:{}", getErrMsg(ret));
        }
        Error("no TF card, so set storage to false");
        return SUCCESS_X;
      }
      Info("getMountDir {} mount to {}",
           cfg_->storageDefault.staticConf.persistenceDevice, mountPath_);
    }

    //初始化TSDB存储引擎
    if (SUCCESS_X != (ret = TsdbEngineHelper::GetInstance()->Init(
                          &cfg_->storageDefault.staticConf, &dynamicConf,
                          &cfg_->tsdbEngine))) {
      dynamicConf.storage = 0;
      ret =
          TsdbConfDBHelper::GetInstance()->GetConfDB()->UpdateConf(dynamicConf);
      if (ret != SUCCESS_X) {
        Error("TsdbEngineHelper init failed, set storage to false failed:{}",
              getErrMsg(ret));
      }
      Error("TsdbEngineHelper init failed, so set storage to false");
      return SUCCESS_X;
      // return ret;
    } else {
      Info("tsdb engine init success");
    }
  }

  //设置最大存储数量
  app = appmgr->GetAppByName("event");
  if (app != nullptr) {
    m_eventApp = dynamic_cast<EventApp *>(app.get());
    m_eventApp->SetEventStorage(dynamicConf.maxEvent);
    Info("Max event :{}", dynamicConf.maxEvent);
  }

  return SUCCESS_X;
}

int TsdbApp::Start() {
  if (!isStarted) {
    //启动数据存储线程池
    setTsdbUpdateFlag(true);
    storageThreadPoolStatus_ = true;
    storageThreadPool_.reserve(cfg_->threadPool.maxThreadNumber);
    for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
      storageThreadPool_.emplace_back(&TsdbApp::storageFunc, this, i);
    }

    Info("tsdb app started success");
    isStarted = true;
  }

  return SUCCESS_X;
}

int TsdbApp::Stop() {
  if (isStarted) {
    //释放数据存储线程
    storageThreadPoolStatus_ = false;
    for (auto &t : storageThreadPool_) {
      t.join();
    }

    Info("tsdb app stopped success");
    isStarted = false;
  }

  return SUCCESS_X;
}

std::string TsdbApp::GetName() { return "tsdb"; }

std::string TsdbApp::GetVersion() { return "0.0.1"; }

int TsdbApp::GetHistoryData(
    std::vector<std::string> &ids, uint64_t begin, uint64_t end,
    std::unordered_map<std::string, std::vector<SpotValue>> &res2values) {
  //只允许查询若干天内的时序数据
  if (begin > end ||
      end - begin >
          uint64_t(cfg_->storageDefault.staticConf.maxSearchTimeLength) * 24 *
              60 * 60) {
    Error("params begin:{} end:{} is out of limit", begin, end);
    return PRAMAS_TIMELIMIT_ERROR;
  }

  //只允许查询若干个以内测点的时序数据
  if (ids.size() >
      (size_t)cfg_->storageDefault.staticConf.maxSearchPointCount) {
    Error("params resource_id size:{} is out of limit", ids.size());
    return PRAMAS_SPOTSIZE_ERROR;
  }

  if (nullptr == TsdbEngineHelper::GetInstance()->GetTsdbEngine()) {
    Error("TsdbEngine NULL");
    return ENGINE_EIXT_ERROR;
  }
  //获取时序数据
  int ret = TsdbEngineHelper::GetInstance()->GetTsdbEngine()->Search(
      ids, begin, end, res2values);
  if (ret != SUCCESS_X) {
    Error("TsdbEngine Search failed:{}", getErrMsg(ret));
  }
  return ret;
}

int TsdbApp::GetHistoryData(const GetHistoryDataReq *request,
                            GetHistoryDataResp *response) {
  //请求的测点列表
  std::vector<std::string> resource_list;
  int size = request->resource_id_size();
  resource_list.reserve(size);
  for (int i = 0; i < size; ++i) {
    resource_list.emplace_back(request->resource_id(i));
  }

  //获取时序数据
  std::unordered_map<std::string, std::vector<SpotValue>> res2values;
  int ret = GetHistoryData(resource_list, request->begin(), request->end(),
                           res2values);
  if (ret != SUCCESS_X) return ret;

  // 同一分钟内同一测点数据求平均值
  for (auto &[rid, values] : res2values) {
    // 按分钟分组：timestamp / 60 -> 同一分钟的 SpotValue 列表
    std::map<uint64_t, std::vector<SpotValue*>> minuteGroups;
    for (auto &sv : values) {
      uint64_t minuteKey = sv.timestamp / 60;
      minuteGroups[minuteKey].push_back(&sv);
    }

    // 对每个分钟组求平均
    std::vector<SpotValue> averaged;
    averaged.reserve(minuteGroups.size());
    for (auto &[minuteKey, group] : minuteGroups) {
      SpotValue avg = *group[0];  // 复制第一个点的元信息
      avg.timestamp = minuteKey * 60;  // 使用分钟整点时间戳

      // 尝试将 value 转为 double 求平均
      double sum = 0;
      int count = 0;
      for (auto *sv : group) {
        try {
          sum += std::stod(sv->value);
          count++;
        } catch (...) {
          // 非数值类型，跳过
        }
      }
      if (count > 0) {
        avg.value = std::to_string(sum / count);
      }
      // 如果全部都是非数值，保留第一个值（已从 group[0] 复制）

      averaged.push_back(std::move(avg));
    }

    values = std::move(averaged);
  }

  //返回结果
  for (auto &it : res2values) {
    ID2Values *data = response->add_data();
    data->set_resource_id(it.first);
    for (auto &spotvalue : it.second) {
      SnapValue *value = data->add_values();
      value->set_time(
          util::UnixTime2Str(spotvalue.timestamp, "%Y-%m-%d %H:%M:%S"));
      value->set_val_snap(spotvalue.value);
    }
  }

  return SUCCESS_X;
}

int TsdbApp::GetTsdbConfig(const Empty *request, GetTsdbConfigResp *response) {
  Debug("useLocalStroage:{},mountPath_:{}", useLocalStroage, mountPath_);
  if (!useLocalStroage) {
    //如果用户插TF卡，则要及时挂载
    if (!getMountDir(cfg_->storageDefault.staticConf.persistenceDevice,
                     mountPath_) ||
        mountPath_.empty()) {
      response->set_tf_volume(0);
      response->set_use_volume(0);
      Error("no TF card");
    }
  }

  //获取磁盘信息
  struct statfs diskInfo;
  int ret = statfs(mountPath_.c_str(), &diskInfo);
  if (ret == -1) {
    Error("statfs {} failed:{}", mountPath_, strerror(errno));
  } else {
    //获取整体和空闲空间，等同df第二列和第四列
    double totalSpace =
        (double)diskInfo.f_bfree * ((double)diskInfo.f_bsize / 1048576.0);
    double spaceUsage = 0.0;
    if (nullptr != TsdbEngineHelper::GetInstance()->GetTsdbEngine()) {
      TsdbEngineHelper::GetInstance()->GetTsdbEngine()->GetSpaceUsage(
          spaceUsage);
    }

    // tf_volume和use_volume单位M
    response->set_tf_volume(totalSpace);
    response->set_use_volume(spaceUsage);
  }
  //获取存储动态配置
  StorageDynamicConf dynamicConf;
  ret = getTsdbConfigFromDbOrDefault(dynamicConf);
  if (ret != SUCCESS_X) {
    Error("getTsdbConfigFromDbOrDefault failed:{}", getErrMsg(ret));
    return ret;
  }

  //与前端协商参数
  response->set_period(dynamicConf.spotTimeInterval / 60);
  response->set_storage_time(dynamicConf.maxPersistenceTime);
  response->set_max_event(dynamicConf.maxEvent);
  if (true == dynamicConf.storage)
    response->set_storage_switch(1);
  else
    response->set_storage_switch(0);

  return SUCCESS_X;
}

int TsdbApp::IsTsdbMount(std::string &mountPath) {
  if (!getMountDir(cfg_->storageDefault.staticConf.persistenceDevice, mountPath_) || mountPath_.empty()) {
    return NORTH_UPD_NO_TF_CARD_ERROR;
  }
  mountPath = mountPath_;
  return SUCCESS_X;
}

int TsdbApp::PostTsdbConfig(const PostTsdbConfigReq *request, Empty *response) {
  //与前端协商参数
  StorageDynamicConf dynamicConf;
  dynamicConf.spotTimeInterval = request->period() * 60;
  dynamicConf.maxPersistenceTime = request->storage_time();
  dynamicConf.storage = request->storage_switch() != 0;
  dynamicConf.maxEvent = request->max_event();
  int ret = 0;

  //如果web页面开启存储。则要检查TF卡是否存在，
  if (dynamicConf.storage) {
    if (0 >= dynamicConf.maxPersistenceTime ||
        0 >= dynamicConf.spotTimeInterval) {
      Error("storage period or storage time less than 0");
      return PARAMS_ERROR;
    }

    if (!useLocalStroage) {
      //判断是否插入TF卡，并获取挂载目录
      if (!getMountDir(cfg_->storageDefault.staticConf.persistenceDevice,
                       mountPath_) ||
          mountPath_.empty()) {
        Error("no TF card");
        return NORTH_UPD_NO_TF_CARD_ERROR;
      }
    }

    //如果没有初始化DB，则创建DB。only init engin
    Info("getMountDir {} mount to {}",
         cfg_->storageDefault.staticConf.persistenceDevice, mountPath_);

    //初始化TSDB存储引擎
    if (SUCCESS_X != (ret = TsdbEngineHelper::GetInstance()->Init(
                          &cfg_->storageDefault.staticConf, &dynamicConf,
                          &cfg_->tsdbEngine))) {
      Error("TsdbEngineHelper init failed:{}", getErrMsg(ret));
      return ret;
    }

    Info("tsdb engine init success");
  }

  //设置TSDB配置数据库
  ret = TsdbConfDBHelper::GetInstance()->GetConfDB()->UpdateConf(dynamicConf);
  if (ret != SUCCESS_X) {
    Error("UpdateConf failed:{}", getErrMsg(ret));
    return ret;
  }

  if (nullptr != TsdbEngineHelper::GetInstance()->GetTsdbEngine()) {
    // TSDB存储引擎更新存储配置
    ret = TsdbEngineHelper::GetInstance()->GetTsdbEngine()->UpdateTsdbConfig(
        &dynamicConf);
    if (ret != SUCCESS_X) {
      Error("TsdbEngine UpdateTsdbConfig failed:{}", getErrMsg(ret));
      return ret;
    }
  } else {
    Error("TsdbEngine is NULL");
  }
  //通知数据存储线程更新TSDB配置
  setTsdbUpdateFlag(true);
  if (m_eventApp != nullptr)
    m_eventApp->SetEventStorage(dynamicConf.maxEvent);
  return SUCCESS_X;
}

int TsdbApp::getTsdbConfigFromDbOrDefault(StorageDynamicConf &dynamicConf) {
  // TSDB配置数据库有数据则反序列化，否则使用默认配置
  int ret = TsdbConfDBHelper::GetInstance()->GetConfDB()->GetConf(dynamicConf);
  if (ret == NOT_EXIST_ERROR) {
    dynamicConf.spotTimeInterval =
        cfg_->storageDefault.dynamicConf.spotTimeInterval;
    dynamicConf.maxPersistenceTime =
        cfg_->storageDefault.dynamicConf.maxPersistenceTime;
    dynamicConf.storage = cfg_->storageDefault.dynamicConf.storage;
    dynamicConf.maxEvent = cfg_->storageDefault.dynamicConf.maxEvent;
    ret = SUCCESS_X;
  }
  //旧版本升级后可能没有maxEent字段
  if (dynamicConf.maxEvent < 0) {
    dynamicConf.maxEvent = cfg_->storageDefault.dynamicConf.maxEvent;
  }
  return ret;
}

void TsdbApp::storageFunc(int threadNum) {
  int size, ret = 0;
  bool hasValue, hasEvent = false;
  std::vector<SpotValue> tmpSVS;

#ifdef PUSHDIRECT
  // uintptr_t bvPtr;
  // uintptr_t svsPtr;
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  std::string data;
  PushValueReq request;
  std::vector<SpotValue> spotValues;
#endif

  //存储配置变更少，主要是工程实施阶段修改，所以读多写少
  //采用COW技术，每个线程冗余一份存储配置，减少互斥锁影响
  StorageDynamicConf dynamicConf;

  Info("tsdb storage thread {} started success", threadNum);
  while (storageThreadPoolStatus_) {
    //存储配置修改时，更新内存中存储配置
    if (tsdbUpdateFlag_[threadNum]) {
      ret = getTsdbConfigFromDbOrDefault(dynamicConf);
      if (ret == SUCCESS_X) {
        tsdbUpdateFlag_[threadNum] = false;
        Info("tsdb storage thread {} update configure success", threadNum);
      }
    }

#ifdef PUSHDIRECT
    pushLock_.lock();
    hasValue = valueQueue_->Pop(wrapper);
    pushLock_.unlock();
#else
    hasValue = valueQueue_->Pop(data);
#endif

    //如果测点队列有数据，且需要持久化存储
    if (hasValue && dynamicConf.storage) {
      tmpSVS.clear();

#ifdef PUSHDIRECT
      size = wrapper->spotvalues->size();
      for (int i = 0; i < size; ++i) {
        if (isStoragePolicySatisfy((*wrapper->spotvalues)[i], dynamicConf)) {
          tmpSVS.emplace_back((*wrapper->spotvalues)[i]);
        }
      }
#else
      //解包队列数据，如果失败丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }

      //转成内部结构
      size = request.spots_size();
      spotValues.resize(size);
      for (int i = 0; i < size; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
        //满足存储策略才落地
        if (isStoragePolicySatisfy(spotValues[i], dynamicConf)) {
          tmpSVS.emplace_back(spotValues[i]);
        }
      }
#endif

      //存储数据，失败则丢弃
      if (nullptr != TsdbEngineHelper::GetInstance()->GetTsdbEngine()) {
        ret = TsdbEngineHelper::GetInstance()->GetTsdbEngine()->Insert(tmpSVS);
        if (ret != SUCCESS_X) {
          Error("TsdbEngine Insert failed:{}", getErrMsg(ret));
        }
      } else {
        Error("TsdbEngine is NULL");
        //避免太过于频繁的刷屏
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      }
    }

#ifdef PUSHDIRECT
    // if (bv) delete bv;
    // if (svs) delete svs;
#endif

    // hasEvent = eventQueue_->Pop(data);
    // if (hasEvent) {//如果事件队列有数据
    //	std::lock_guard<std::mutex> lock(nameToNorthLock_);
    //	for (auto & nn : nameToNorth_) {
    //	}
    //}

    if (!hasValue && !hasEvent) {  //队列没数据则休眠
      // Info("storage thread {} has no data to consume, waiting for queue
      // data...", threadNum);
      std::this_thread::sleep_for(
          std::chrono::milliseconds(cfg_->subscribe.sleepInterval));
    }
  }
  Info("tsdb storage thread {} stopped success", threadNum);
}

void TsdbApp::setTsdbUpdateFlag(bool flag) {
  // atomic<T>禁止拷贝构造函数和拷贝赋值函数，只能用deque，参考链接如下：
  // https://stackoverflow.com/questions/13193484/how-to-declare-a-vector-of-atomic-in-c
  if (tsdbUpdateFlag_.empty()) {
    for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
      tsdbUpdateFlag_.emplace_back(flag);
    }
  } else {
    for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
      tsdbUpdateFlag_[i] = flag;
    }
  }
}

bool TsdbApp::isStoragePolicySatisfy(const SpotValue &sv,
                                     const StorageDynamicConf &dynamicConf) {
  //采用间隔存储策略，即下一条数据时间戳必须大于当前数据时间戳一定值才会存储
  std::lock_guard<std::mutex> lock(res2TimeLock_);
  auto it = res2Time_.find(sv.resource_id);
  do {
    //运行中修改时间至以前，刷新时间差
    if (it != res2Time_.end() && sv.timestamp < startTimeStamp_ + it->second) {
      Error(
          "systime has been reset,sv.timestamp:{},startTimeStamp_ + "
          "it->second:{}",
          sv.timestamp, startTimeStamp_ + it->second);
      startTimeStamp_ = sv.timestamp;
      break;
    }
    if (it != res2Time_.end() &&
        sv.timestamp <
            startTimeStamp_ + it->second + dynamicConf.spotTimeInterval) {
      return false;
    }
  } while (0);

  res2Time_[sv.resource_id] = uint32_t(sv.timestamp - startTimeStamp_);
  return true;
}

void TsdbApp::interpolateToMinuteInterval(
    std::unordered_map<std::string, std::vector<SpotValue>>& res2values,
    uint64_t begin, uint64_t end) {
  for (auto& [rid, values] : res2values) {
    // 按时间排序
    std::sort(values.begin(), values.end(),
              [](const SpotValue& a, const SpotValue& b) {
                return a.timestamp < b.timestamp;
              });

    std::vector<SpotValue> filled;
    size_t idx = 0;
    std::string lastVal = "-";
    uint16_t lastQuality = 0;
    XbrotherStatus lastStatus = XbrotherStatus::Normal;

    for (uint64_t t = begin; t <= end; t += 60) {
      // 找到 <= t 的最后一个原始点，取其值
      while (idx < values.size() && values[idx].timestamp <= t) {
        lastVal = values[idx].value;
        lastQuality = values[idx].quality;
        lastStatus = values[idx].status;
        idx++;
      }
      SpotValue sp;
      sp.resource_id = rid;
      sp.timestamp = t;
      sp.value = lastVal;
      sp.quality = lastQuality;
      sp.status = lastStatus;
      filled.push_back(std::move(sp));
    }
    values = std::move(filled);
  }
}

bool TsdbApp::isValueChanged(const SpotValue& sv) {
  std::lock_guard<std::mutex> lock(lastStoredValueLock_);
  auto it = lastStoredValue_.find(sv.resource_id);
  if (it == lastStoredValue_.end()) {
    lastStoredValue_[sv.resource_id] = sv.value;
    return true;  // 首次记录
  }
  if (it->second != sv.value) {
    it->second = sv.value;
    return true;  // 值变化
  }
  return false;  // 值未变化
}

IApp *CreateApp() { return TsdbApp::GetInstance(); }

}  // namespace xboard
}  // namespace xbrother
