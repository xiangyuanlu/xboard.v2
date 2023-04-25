#pragma once

#include <atomic>
#include <shared_mutex>
#include <thread>

#include "internal/app/tsdb/tsdb_engine.h"
#include "internal/pkg/config/fileengineconf.h"

namespace xbrother {
namespace xboard {

enum CompressType
{
  Identity,
  Zstd,
};

#pragma pack(1)
struct BlockInfo {
  uint32_t startTs;        // 开始时间
  uint32_t endTs;          // 结束时间
  uint16_t maxSportId;     // 该块存储的最大测点id
  uint16_t spotUnitCount;  // 存储按count数对齐，默认10
  uint32_t dataLen;        // 数据长度，（如果开启压缩，则为压缩后的数据长度）
  uint8_t compressType;    //压缩类型 0：无压缩 1：zstd压缩
  uint8_t padding;         //填充位
  uint16_t crc;            // 该块的crc
};

struct SpotUnitHead {
  uint16_t id;         // 整型测点id
  uint16_t realCount;  //  按Value_count对齐，不足的空白补齐；
  uint32_t refTs;      // 参照时间
};
#pragma pack()

struct SpotUnit {
  uint16_t deltaTs;    // 时间差值
  uint32_t timestamp;  // 时间
  float value;         // 测点值
};

class TsdbEngineFile : public ITsdbEngine {
  public:
  TsdbEngineFile();

  ~TsdbEngineFile() override;

  int Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const std::string &conf) override;

  int Search(std::vector<std::string> &res, uint64_t begin, uint64_t end, std::unordered_map<std::string, std::vector<SpotValue>> &res2values) override;

  int Insert(const std::vector<SpotValue> &spotValues) override;

  int UpdateTsdbConfig(const StorageDynamicConf *dynamicConf) override;

  int GetSpaceUsage(double &usage) override;

  private:
  void SaveToFileLoop();
  int FindIdByResourceId(const std::string &resourceId, bool isAdd);
  void WriteSpotIdToFile();
  void WriteDataToFile();
  unsigned short int CheckCRC(unsigned char *array, int length);
  bool ScanDir(uint64_t begin, uint64_t end, std::vector<std::string> &files, bool deleteCheck);
  void DeleteFilesOutdate();

  private:
  std::string mainDir_;      //数据存储主目录
  int maxSearchTimeLength_;  //单次读的最大时间跨度，以免运算量过大，导致堆异常、性能下降等问题
  int maxSearchPointCount_;  //单次读的最大测点数量，以免运算量过大，导致堆异常、性能下降等问题

  std::atomic<int> maxPersistenceTime_;  //持久化最大时间(单位：天)
  std::atomic<int> spotTimeInterval_;

  std::unordered_map<std::string, uint16_t> spotMap_;
  std::mutex spotMutex_;
  bool isAddSpot_ = false;

  // file 特有参数
  uint16_t maxSpotMemoryCount_;  //单个测点在内存中存储的数据个数
  CompressType compressType_;    //压缩方式 zstd:启动zstd压缩  identity:不压缩
  bool loopRun_;

  std::map<uint16_t, std::list<SpotUnit>> idToDatasMap_;
  std::mutex dataMutex_;

  char *blockBuff_ = nullptr;
  int blockBuffSize_ = 0;

  char *compressBuff_ = nullptr;
  int compressBuffSize_ = 0;
  int timeZone = 8;

  int invaildSpots = 0;
  std::thread work_thread_;
};
}  // namespace xboard
}  // namespace xbrother
