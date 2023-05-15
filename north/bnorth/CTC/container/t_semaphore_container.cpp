
#include "t_semaphore_container.h"

#include "CTC_define.h"
#include "CTC_indexer.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {
using namespace ctc;

bool TSemaphoreContainer::Load(const SpotProxy<SpotResource>& spotNode, std::shared_ptr<AbstractIndexer> indexer) {
  auto ctcIndexer = std::static_pointer_cast<CTCIndexer>(indexer);
  const auto& spotIndexer = ctcIndexer->GetSpotIndexer();
  // TODO：设置meaning、status，转化Type
  m_buffer.SPID = spotNode.spid;
  m_buffer.MeasuredVal = spotNode.spotData.spotValuePtr->value;
  m_buffer.ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->timestamp, CTCDefine::TIME_FORMAT);
  m_buffer.Type = spotNode.spotData.spotMessage[spotIndexer.SignalType()];
  return true;
}

void TSemaphoreContainer::GetTSemaphore(TSemaphore& result) { result = std::move(m_buffer); }

bool TSemaphoresContainer::Load(const std::unordered_map<std::string_view, SpotProxy<SpotResource>>& spotNodes,
                                std::shared_ptr<AbstractIndexer> indexer) {
  auto ctcIndexer = std::static_pointer_cast<CTCIndexer>(indexer);
  const auto& spotIndexer = ctcIndexer->GetSpotIndexer();
  for (const auto& [key, spotNode] : spotNodes) {
    TSemaphore spot;
    spot.SPID = key;
    spot.MeasuredVal = spotNode.spotData.spotValuePtr->value;
    spot.ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->timestamp, CTCDefine::TIME_FORMAT);
    spot.Type = spotNode.spotData.spotMessage[spotIndexer.SignalType()];
    m_buffer.emplace_back(spot);
  }
  return true;
}

void TSemaphoresContainer::GetTSemaphores(std::vector<TSemaphore>& result) { result = std::move(m_buffer); }

}  // namespace xboard
}  // namespace xbrother
