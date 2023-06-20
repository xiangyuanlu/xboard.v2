#pragma once

#include <shared_mutex>
#include <thread>

#include "b_storage_abstract.h"
#include "b_storage_data_convert.h"
namespace xbrother {
namespace xboard {

//按时间间隔存储
class BStorageByInterval : public BStorageByAbstract {
 public:
  BStorageByInterval();
  ~BStorageByInterval();

  //初始化
  int Init(const std::string& type) override;
  //存储
  int Storage(const SpotValue& spot) override;

 private:
  time_t GetNextTime(int interval);
  void Save2File();
  std::string Time2String(time_t time);

 protected:
  // std::string m_path{};
  // SpotValue m_lastValue{};
  // StorageRule m_rule{};

 private:
  SpotValue m_minValue{};
  SpotValue m_maxValue{};
  time_t m_nextSaveTime{};
  time_t m_curStart{};
  time_t m_curEnd{};
};

}  // namespace xboard
}  // namespace xbrother