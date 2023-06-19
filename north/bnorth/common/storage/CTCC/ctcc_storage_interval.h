#pragma once

#include <shared_mutex>
#include <thread>

#include "../b_storage_data_convert.h"
#include "../b_storage_interval.h"
namespace xbrother {
namespace xboard {

//按时间间隔存储
class CTCCStorageByInterval : public BStorageByInterval {
 public:
  CTCCStorageByInterval();
  ~CTCCStorageByInterval();

  //初始化
  int Init(const std::string& type) override;
  //反初始化
  // int Unmarshal(const std::string& rule) override;
  //存储
  int Storage(const SpotValue& spot) override;

  int Check() override;

 private:
  //线程相关
  int TimerLoop();  //循环检测

  time_t GetCurTime();

  time_t GetNextTime(int interval);

  time_t GetStartTime();

  time_t GetEndTime(int interval);

  void Save2File();
  std::string Time2String(time_t time);

 protected:
  // StorageRule m_rule{};
  // std::string m_path{};
  // std::string m_date{};
  // SpotValue m_lastValue{};
 private:
  SpotValue m_minValue{};
  SpotValue m_maxValue{};
  time_t m_nextSaveTime{};
  time_t m_curStart{};
  time_t m_curEnd{};
  time_t m_maxTime{};
  time_t m_minTime{};
};
}  // namespace xboard
}  // namespace xbrother