#pragma once

#include "internal/pkg/config/subscribeconf.h"
#include "internal/pkg/config/threadpoolconf.h"

namespace xbrother {

//配置数据库配置
struct ConfDBConf {
  std::string name;  //数据库名称
  std::string conf;  //数据库配置文件

  XPACK(O(name, conf));
};

//静态存储配置
struct StorageStaticConf {
  int maxSearchTimeLength;  //单次读的最大时间跨度，以免运算量过大，导致堆异常、性能下降等问题
  int maxSearchPointCount;  //单次读的最大测点数量，以免运算量过大，导致堆异常、性能下降等问题
  std::string persistenceDevice;        //持久化存储设备
  std::string persistenceDir;           //持久化存储目录（相对于持久化存储设备根目录）
  bool useLocalStorage;                 //是否启用本地存储
  std::string localPersistenceHeadDir;  //持久化存储目录头
  XPACK(O(maxSearchTimeLength, maxSearchPointCount, persistenceDevice, persistenceDir, useLocalStorage,
          localPersistenceHeadDir));
};

//动态存储配置
struct StorageDynamicConf {
  int spotTimeInterval;    //测点存储周期
  int maxPersistenceTime;  //持久化最大时间(单位：天)
  bool storage;            //是否持久化存储
  int maxEvent;            //最大事件存储数量
  StorageDynamicConf() {
    spotTimeInterval = 0;
    maxPersistenceTime = 0;
    storage = false;
    maxEvent = false;
  }
  XPACK(O(spotTimeInterval, maxPersistenceTime, storage, maxEvent));
};

//默认存储配置
struct StorageDefaultConf {
  StorageStaticConf staticConf;
  StorageDynamicConf dynamicConf;

  XPACK(O(staticConf, dynamicConf));
};

// TSDB存储引擎配置
struct TsdbEngineConf {
  std::string name;  //存储引擎名称
  std::string conf;  //存储引擎配置文件

  XPACK(O(name, conf));
};

// TSDB服务配置，对应tsdb.json
struct TsdbConf {
  ThreadPoolConf threadPool;
  ConfDBConf confDB;
  SubscribeConf subscribe;
  StorageDefaultConf storageDefault;
  TsdbEngineConf tsdbEngine;

  XPACK(O(threadPool, confDB, subscribe, storageDefault, tsdbEngine));
};

}  // namespace xbrother
