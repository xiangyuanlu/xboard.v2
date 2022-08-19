#pragma once

#include <atomic>
#include <shared_mutex>
#include <thread>

#include "internal/app/tsdb/tsdb_engine.h"
#include "internal/pkg/config/leveldbconf.h"
#include "third_party/leveldb/include/leveldb/db.h"

namespace xbrother {
namespace xboard {

class TsdbEngineLeveldb : public ITsdbEngine {
  public:
  TsdbEngineLeveldb();

  ~TsdbEngineLeveldb() override;

  int Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const std::string &conf) override;

  int Search(std::vector<std::string> &res, uint64_t begin, uint64_t end, std::unordered_map<std::string, std::vector<SpotValue>> &res2values) override;

  int Insert(const std::vector<SpotValue> &spotValues) override;

  int UpdateTsdbConfig(const StorageDynamicConf *dynamicConf) override;

  int GetSpaceUsage(double &usage) override;

  private:
  //根据当前时间及最大存储天数打开所有的数据库
  int openDbs(time_t curtime);

  //根据数据库目录，打开数据库
  int openDb(const std::string &dbDir, leveldb::DB *&db);

  //磁盘清理函数
  void diskCleanFunc();

  //判断目录是否被打开
  bool isOpenDirs(const char *dirName);

  //根据时间戳或日期定位打开的数据库
  std::pair<std::string, leveldb::DB *> findOpenDbAndDirByTime(uint64_t t);
  std::pair<std::string, leveldb::DB *> findOpenDbAndDirByDay(const std::string &day);

  //将测点数据写入数据库
  int setValueToDb(const std::vector<SpotValue> &spotValues, const std::pair<std::string, leveldb::DB *> &pr);

  private:
  std::string mainDir_;                 //数据存储主目录
  std::atomic<int> maxStorageTime_;     //存储最长天数
  std::atomic<int> storageInterval_;    //存储间隔
  leveldb::Options dbOptions_;          //控制数据库行为的选项
  leveldb::ReadOptions readOptions_;    //控制读操作的选项
  leveldb::WriteOptions writeOptions_;  //控制写操作的选项
  std::list<std::pair<std::string,
                      leveldb::DB *>> openDbAndDirs_;  //打开的数据库及目录
  std::shared_mutex openDbAndDirsLock_;                //读写锁
  std::thread diskCleanThread_;                        //磁盘清理线程

  bool aliveSign;  //线程存活标志
};

}  // namespace xboard
}  // namespace xbrother
