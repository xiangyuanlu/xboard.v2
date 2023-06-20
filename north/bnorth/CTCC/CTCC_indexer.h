// PS：设备资源索引和测点资源索引都通过该类获取
#pragma once

#include "resource/abstract_indexer.h"

namespace xbrother {
namespace xboard {

//设备信息索引
class CTCCDeviceIndexer {
 public:
  bool Load();

  int DeviceName() const { return m_DeviceName; }
  int DeviceHLType() const { return m_DeviceHLType; }
  int DeviceType() const { return m_DeviceType; }

 private:
  int m_DeviceName;
  int m_DeviceHLType;
  int m_DeviceType;
};

//测点信息索引
class CTCCSpotIndexer {
 public:
  bool Load();

  int SPName() const { return m_SPName; }
  int SpNiceName() const { return m_SpNiceName; }
  int SPType() const { return m_SPType; }
  int Unit() const { return m_Unit; }
  int SignalType() const { return m_SignalType; }
  int AlarmMeaning() const { return m_AlarmMeaning; }
  int NormalMeaning() const { return m_NormalMeaning; }
  int mapperValue() const { return m_mapperValue; }

 private:
  int m_SPName;
  int m_SpNiceName;
  int m_SPType;
  int m_Unit;
  int m_SignalType;
  int m_AlarmMeaning;
  int m_NormalMeaning;
  int m_mapperValue;
};

//组合设备索引和测点索引
class CTCCIndexer : public AbstractIndexer {
 public:
  bool Load() override;
  const CTCCDeviceIndexer& GetDeviceIndexer() const { return m_deviceIndexer; }
  const CTCCSpotIndexer& GetSpotIndexer() const { return m_spotIndexer; }

 private:
  CTCCDeviceIndexer m_deviceIndexer;
  CTCCSpotIndexer m_spotIndexer;
};

}  // namespace xboard
}  // namespace xbrother