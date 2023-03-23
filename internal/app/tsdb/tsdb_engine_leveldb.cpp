#include "internal/app/tsdb/tsdb_engine_leveldb.h"

#include <dirent.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#include <iomanip>
#include <sstream>

#include "configs/config_json.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/os/dir.h"
#include "pkg/util/os/mount.h"
#include "pkg/util/time/x_format.h"
#include "third_party/leveldb/include/leveldb/cache.h"
#include "third_party/leveldb/include/leveldb/filter_policy.h"

namespace xbrother {
namespace xboard {

TsdbEngineLeveldb::TsdbEngineLeveldb() : maxStorageTime_(0), storageInterval_(0), aliveSign(true) {}

TsdbEngineLeveldb::~TsdbEngineLeveldb() {
  //关闭数据库实例
  for (auto &pr : openDbAndDirs_) {
    if (pr.second) {
      delete pr.second;
      Info("close leveldb {} success", pr.first);
    }
  }

  aliveSign = false;
  diskCleanThread_.join();
}

int TsdbEngineLeveldb::Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const std::string &conf) {
  int ret = 0;

  std::string mountPath;
  if (staticConf->useLocalStorage) {
    //判断是否使用本地空间
    mountPath = staticConf->localPersistenceHeadDir;
  } else {
    //判断是否插入TF卡，并获取挂载目录
    if (!getMountDir(staticConf->persistenceDevice, mountPath) || mountPath.empty()) {
      Error("no TF card");
      return NOT_EXIST_ERROR;
    }
  }

  //数据存储目录不存在则创建
  mainDir_ = mountPath + "/" + staticConf->persistenceDir;
  if (createDir(mainDir_.c_str(), 0755) != 0) {
    Error("createDir dir:{} failed", mainDir_);
    return DIR_CREATE_ERROR;
  }
  Info("leveldb create main dir {} success", mainDir_);

  //设置最长存储天数和存储间隔
  maxStorageTime_ = dynamicConf->maxPersistenceTime;
  storageInterval_ = dynamicConf->spotTimeInterval;

  //根据环境配置组合生成agents配置
  std::shared_ptr<LevelDBConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<LevelDBConf>(conf, leveldb_json, cfg);

  //初始化DB选项
  dbOptions_.create_if_missing = true;
  dbOptions_.write_buffer_size = cfg->DbOption.write_buffer_size;
  dbOptions_.max_open_files = cfg->DbOption.max_open_files;
  dbOptions_.block_cache = leveldb::NewLRUCache(cfg->DbOption.block_cache_size);
  dbOptions_.block_size = cfg->DbOption.block_size;
  dbOptions_.max_file_size = cfg->DbOption.max_file_size;
  dbOptions_.compression = cfg->DbOption.compression ? leveldb::kSnappyCompression : leveldb::kNoCompression;
  dbOptions_.filter_policy = leveldb::NewBloomFilterPolicy(cfg->DbOption.bits_per_key);

  //初始化读选项
  readOptions_.verify_checksums = cfg->ReadOption.verify_checksums;
  readOptions_.fill_cache = cfg->ReadOption.fill_cache;

  //初始化写选项
  writeOptions_.sync = cfg->WriteOption.sync;

  //打开数据库，一天一个实例
  ret = openDbs(time(nullptr));
  if (ret != SUCCESS_X) {
    Error("openDbs failed:{}", getErrMsg(ret));
    return ret;
  }

  //启动磁盘清理线程
  diskCleanThread_ = std::thread(&TsdbEngineLeveldb::diskCleanFunc, this);

  diskCleanThread_.detach();

  return SUCCESS_X;
}

int TsdbEngineLeveldb::Search(std::vector<std::string> &res, uint64_t begin, uint64_t end,
                              std::unordered_map<std::string, std::vector<SpotValue>> &res2values) {
  std::shared_lock<std::shared_mutex> lock(openDbAndDirsLock_);

  //确定实际查询开始时间
  std::string beginDay;
  uint64_t t = begin;
  auto beginIter = openDbAndDirs_.begin();
  for (; t <= end; t += 86400) {
    beginDay = util::UnixTime2Str(t, "%Y%m%d");
    if (beginDay >= beginIter->first) break;
  }
  if (t > end) {
    Warn("begin:{} end:{} exceed oldest db:{}", begin, end, beginIter->first);
    return SUCCESS_X;
  }
  uint64_t beginTime = t == begin ? begin : t - util::OffsetTimeFromZero(t);

  //定位数据库查询开始索引
  for (; beginIter != openDbAndDirs_.end(); beginIter++) {
    if (beginDay <= beginIter->first) break;
  }
  if (beginIter == openDbAndDirs_.end()) {
    Warn("begin:{} end:{} exceed newest db:{}", begin, end, openDbAndDirs_.back().first);
    return SUCCESS_X;
  }

  //对测点列表升序排序
  std::sort(res.begin(), res.end());

  int offset = 0;
  char status = 0;
  uint64_t zeroTime = 0;
  char value[256] = {0};
  std::stringstream beginOffset, endOffset;
  std::string startStr, endStr;
  leveldb::Iterator *leveldbIter = nullptr;

  //遍历数据库起始到结束索引获取时序数据
  for (auto it = beginIter; it != openDbAndDirs_.end(); it++) {
    //超过查询区间
    zeroTime = util::Str2UnixTime(it->first + "000000", "%4d%2d%2d%2d%2d%2d");
    if (zeroTime > end) break;
    if (it->first.empty() || !it->second) continue;

    //计算查询当天的真实时间区间偏移
    beginOffset.str("");
    if (it == beginIter) {
      beginOffset << std::setw(5) << std::setfill('0') << util::OffsetTimeFromZero(beginTime);
    } else {
      beginOffset << "00000";
    }
    endOffset.str("");
    if (zeroTime + 86399 > end) {
      endOffset << std::setw(5) << std::setfill('0') << util::OffsetTimeFromZero(end);
    } else {
      endOffset << "86399";
    }

    //遍历每个测点，迭代数据库获取数据
    leveldbIter = it->second->NewIterator(readOptions_);
    for (auto &id : res) {
      //根据时间区间偏移构建key
      startStr = id + ":" + beginOffset.str();
      endStr = id + ":" + endOffset.str();

      //获取某个测点时间区间偏移范围内的值
      for (leveldbIter->Seek(startStr); leveldbIter->Valid() && leveldbIter->key().ToString() <= endStr; leveldbIter->Next()) {
        offset = status = -1;
        value[0] = 0;
        sscanf(leveldbIter->key().data(), "%*[^:]:%d", &offset);
        sscanf(leveldbIter->value().data(), "%[^:]:%c", value, &status);
        if (offset == -1 || status == -1 || value[0] == 0) continue;

        if (res2values.find(id) == res2values.end()) {
          res2values[id] = std::vector<SpotValue>();
        }
        // set spot id dummy value 1, spot id only used by north
        res2values[id].emplace_back("", 1, id, value, XbrotherStatus(status), zeroTime + offset);
      }

      //检查扫描过程是否有错误
      if (!leveldbIter->status().ok()) {
        Error("scan db:{} from:{} to:{} failed:{}", it->first, startStr, endStr, leveldbIter->status().ToString());
        delete leveldbIter;
        return SCAN_DB_ERROR;
      }
    }
    delete leveldbIter;
  }

  return SUCCESS_X;
}

int TsdbEngineLeveldb::Insert(const std::vector<SpotValue> &spotValues) {
  if (spotValues.empty()) return SUCCESS_X;

  //最新和最老的打开数据库
  openDbAndDirsLock_.lock_shared();
  auto frontOpenDbAndDir = openDbAndDirs_.front();
  auto backOpenDbAndDir = openDbAndDirs_.back();
  openDbAndDirsLock_.unlock_shared();

  //计算新一天的日期
  std::string nextDay = util::UnixTime2Str(util::Str2UnixTime(backOpenDbAndDir.first + "000000", "%4d%2d%2d%2d%2d%2d") + 86400, "%Y%m%d");

  // 1.大部分情况会落到当前打开的数据库
  // 2.少部分情况是新一天的数据
  // 3.极少部分会落在历史数据库
  // 4.超出存储最长天数的数据则丢弃
  std::string day;
  std::vector<SpotValue> vec1, vec2, vec3;
  for (auto &sv : spotValues) {
    day = util::UnixTime2Str(sv.timestamp, "%Y%m%d");
    if (day == backOpenDbAndDir.first) {
      vec1.emplace_back(sv);
    } else if (day == nextDay) {
      vec2.emplace_back(sv);
    } else if (day >= frontOpenDbAndDir.first && day < backOpenDbAndDir.first) {
      vec3.emplace_back(sv);
    }
  }

  //第一种情况，直接存储
  int ret = setValueToDb(vec1, backOpenDbAndDir);
  if (ret != SUCCESS_X) return ret;

  //第三种情况，定位数据库后存储
  ret = setValueToDb(vec3, std::make_pair<std::string, leveldb::DB *>("", nullptr));
  if (ret != SUCCESS_X) return ret;

  //针对第二种情况，需要更新全局的打开数据库信息
  if (!vec2.empty()) {
    std::unique_lock<std::shared_mutex> lock(openDbAndDirsLock_);

    backOpenDbAndDir = openDbAndDirs_.back();
    if (backOpenDbAndDir.first == nextDay) {
      ret = setValueToDb(vec2, backOpenDbAndDir);
      if (ret != SUCCESS_X) return ret;
    } else if (backOpenDbAndDir.first < nextDay) {
      //第二种情况，创建新数据库并存储
      leveldb::DB *db = nullptr;
      ret = openDb(mainDir_ + "/" + nextDay, db);
      if (ret != SUCCESS_X) return ret;
      ret = setValueToDb(vec2, std::pair(nextDay, db));
      if (ret != SUCCESS_X) return ret;

      openDbAndDirs_.emplace_back(nextDay, db);
      //存储天数有限，关闭老的数据库
      if (maxStorageTime_ < int(openDbAndDirs_.size())) {
        for (int i = int(openDbAndDirs_.size()) - maxStorageTime_; i > 0; --i) {
          if (openDbAndDirs_.front().second) {
            delete openDbAndDirs_.front().second;
          }
          openDbAndDirs_.pop_front();
        }
      }
    }
  }

  return SUCCESS_X;
}

int TsdbEngineLeveldb::UpdateTsdbConfig(const StorageDynamicConf *dynamicConf) {
  if (maxStorageTime_ != dynamicConf->maxPersistenceTime) {
    //更新存储最长天数
    maxStorageTime_ = dynamicConf->maxPersistenceTime;

    //更新存储间隔
    storageInterval_ = dynamicConf->spotTimeInterval;
  }

  return SUCCESS_X;
}

// TODO:计算预估占用空间
int TsdbEngineLeveldb::GetSpaceUsage(double &usage) {
  usage = 0;
  return 0;
}

int TsdbEngineLeveldb::openDbs(time_t curtime) {
  int ret = 0;
  std::string day, dbDir;
  leveldb::DB *db = nullptr;

  //历史数据库目录不存在则跳过，否则打开或创建（create_if_missing）
  for (int i = maxStorageTime_ - 1; i >= 0; --i) {
    day = util::UnixTime2Str(curtime - i * 86400, "%Y%m%d");
    dbDir = mainDir_ + "/" + day;

    if (i > 0 && access(dbDir.c_str(), F_OK) != 0) {
      openDbAndDirs_.emplace_back(day, nullptr);
      Info("dir:{} is not exist, skip open leveldb", dbDir);
      continue;
    }

    if (SUCCESS_X != (ret = openDb(dbDir, db))) return ret;
    openDbAndDirs_.emplace_back(day, db);
  }

  return SUCCESS_X;
}

int TsdbEngineLeveldb::openDb(const std::string &dbDir, leveldb::DB *&db) {
  leveldb::Status status = leveldb::DB::Open(dbOptions_, dbDir, &db);
  if (!status.ok()) {
    Error("open leveldb dir:{} failed:{}", dbDir, status.ToString());
    return OPEN_DB_ERROR;
  }
  Info("open leveldb dir:{} success", dbDir);
  return SUCCESS_X;
}

void TsdbEngineLeveldb::diskCleanFunc() {
  Info("disk clean thread started success for leveldb");

  int timeAddUPp = 0;
  while (aliveSign) {
    //每5s检测一次线程标志，时间积累到一天执行清除
    if (timeAddUPp % (5 * 12 * 60 * 24) == 0) {
      //切换到数据存储主目录
      if (chdir(mainDir_.c_str()) != 0) {
        Error("chdir dir:{} failed:{}, quit disk clean thread", mainDir_, strerror(errno));
        return;
      }
      Info("disk clean thread chdir to {} success", mainDir_);

      //打开数据存储主目录
      DIR *dir = opendir(mainDir_.c_str());
      if (dir == NULL) {
        Error("opendir dir:{} failed:{}, quit disk clean thread", mainDir_, strerror(errno));
        return;
      }
      Info("disk clean thread opendir {} success", mainDir_);

      //扫描数据存储主目录
      struct dirent *ptr = NULL;
      while ((ptr = readdir(dir)) != NULL) {
        //跳过当前和父目录
        if (strcmp(ptr->d_name, ".") == 0 || strcmp(ptr->d_name, "..") == 0) continue;

        //目录文件如果满足删除条件则删除
        if (ptr->d_type == DT_DIR) {
          auto pr = findOpenDbAndDirByDay(ptr->d_name);
          if (pr.first.empty() || !pr.second) {
            if (deleteDir(ptr->d_name) != 0) {
              Error("deleteDir dir:{} failed", ptr->d_name);
            } else {
              Info("disk clean thread deleteDir {} success", ptr->d_name);
            }
          }
          continue;
        }

        //非目录文件直接删除
        if (unlink(ptr->d_name) != 0) {
          Error("unlink file:{} failed:{}", ptr->d_name, strerror(errno));
        } else {
          Info("disk clean thread unlink {} success", ptr->d_name);
        }
      }

      //关闭数据存储主目录
      closedir(dir);
      Info("disk clean thread closedir {} and sleeping...", mainDir_);
      timeAddUPp = 0;
    }

    //一天清理一次
    std::this_thread::sleep_for(std::chrono::seconds(5));
    timeAddUPp += 5;
  }
  Info("disk clean thread stopped success for leveldb");
}

std::pair<std::string, leveldb::DB *> TsdbEngineLeveldb::findOpenDbAndDirByTime(uint64_t t) { return findOpenDbAndDirByDay(util::UnixTime2Str(t, "%Y%m%d")); }

std::pair<std::string, leveldb::DB *> TsdbEngineLeveldb::findOpenDbAndDirByDay(const std::string &day) {
  //打开目录数量很少，直接遍历
  std::shared_lock<std::shared_mutex> lock(openDbAndDirsLock_);
  for (auto &pr : openDbAndDirs_) {
    if (pr.first == day) return pr;
  }
  return std::make_pair<std::string, leveldb::DB *>("", nullptr);
}

int TsdbEngineLeveldb::setValueToDb(const std::vector<SpotValue> &spotValues, const std::pair<std::string, leveldb::DB *> &pr) {
  std::stringstream key, value;
  leveldb::Status status;
  std::pair<std::string, leveldb::DB *> tmpPr;

  for (auto &sv : spotValues) {
    if (!pr.second)
      tmpPr = findOpenDbAndDirByTime(sv.timestamp);
    else
      tmpPr = pr;

    if (tmpPr.second) {
      //构造key和value
      key.str("");
      key << sv.resource_id << ":";
      key << std::setw(5) << std::setfill('0');
      key << util::OffsetTimeFromZero(sv.timestamp);
      value.str("");
      value << sv.value << ":" << sv.status;

      status = tmpPr.second->Put(writeOptions_, key.str(), value.str());
      if (!status.ok()) {
        Error("write db:{} key:{} value:{} failed:{}", tmpPr.first, key.str(), value.str(), status.ToString());
        return WRITE_DB_ERROR;
      }
    }
  }

  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
