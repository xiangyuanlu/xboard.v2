#pragma once

#include "CTC_message.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

class TSemaphoreContainer : public ISpotContainer {
 public:
  bool Load(const SpotProxy<SpotResource>& spotNode, std::shared_ptr<AbstractIndexer> indexer);
  void GetTSemaphore(TSemaphore& result);

 private:
  TSemaphore m_buffer;
};

// class ISpotsContainer {
//  public:
//   virtual void Load(const std::unordered_map<std::string_view, SpotProxy<SpotResource>>& spotNodes) = 0;
// };

class TSemaphoresContainer : public ISpotsContainer {
 public:
  bool Load(const std::unordered_map<std::string_view, SpotProxy<SpotResource>>& spotNodes,
            std::shared_ptr<AbstractIndexer> indexer);
  void GetTSemaphores(std::vector<TSemaphore>& result);

 private:
  std::vector<TSemaphore> m_buffer;
};

}  // namespace xboard
}  // namespace xbrother
