#pragma once

#include "CTCC_indexer.h"
#include "CTCC_message.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

namespace TSemaphoreAdapter {

enum class ConvertResult {
  Success,      //成功
  Not_Found,    // id不存在
  Config_Error  //系统配置错误
};

ConvertResult Spot2TSemaphore(const SpotProxy<SpotResource>& spotSource, const CTCCSpotIndexer& indexer,
                              TSemaphore& result);
}  // namespace TSemaphoreAdapter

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
  const std::vector<std::string>& GetNotFoundSpids();

 private:
  std::vector<TSemaphore> m_successSpots;
  std::vector<std::string> m_notFoundSpids;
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
