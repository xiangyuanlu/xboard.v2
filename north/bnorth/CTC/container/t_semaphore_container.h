#pragma once

#include "CTC_indexer.h"
#include "CTC_message.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

namespace TSemaphoreAdapter {
bool Spot2TSemaphore(const SpotProxy<SpotResource>& spotSource, const CTCSpotIndexer& indexer, TSemaphore& result);
}

class TSemaphoreContainer : public ISpotContainer {
 public:
  bool Load(const SpotProxy<SpotResource>& spotNode);
  void GetTSemaphore(TSemaphore& result);

 private:
  TSemaphore m_buffer;
};

class TSemaphoresContainer : public ISpotsContainer {
 public:
  bool Load(const std::unordered_map<std::string, SpotProxy<SpotResource>>& spotNodes);
  void GetTSemaphores(std::vector<TSemaphore>& result);

 private:
  std::vector<TSemaphore> m_buffer;
};

class AllTSemaphoreContainer : public IAllResourceContainer {
 public:
  bool Load(const std::unordered_map<std::string, DeviceProxy<SpotResource, DeviceResource>>& nodes);
  void GetAllDeviceTSemaphores(DeviceList<DeviceTSemaphores>& result);

 private:
  DeviceList<DeviceTSemaphores> m_buffer;
};

}  // namespace xboard
}  // namespace xbrother
