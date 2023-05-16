
#include "t_semaphore_container.h"

#include "CTC_center.h"
#include "CTC_define.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {
using namespace ctc;

bool TSemaphoreContainer::Load(const SpotProxy<SpotResource>& spotNode) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  // TODO：设置meaning、status，转化Type
  m_buffer.SPID = spotNode.spid;
  m_buffer.MeasuredVal = spotNode.spotData.spotValuePtr->value;
  m_buffer.ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->timestamp, CTCDefine::TIME_FORMAT);
  m_buffer.Type = spotNode.spotData.spotMessage[spotIndexer.SignalType()];
  return true;
}

void TSemaphoreContainer::GetTSemaphore(TSemaphore& result) { result = std::move(m_buffer); }

bool TSemaphoresContainer::Load(const std::unordered_map<std::string_view, SpotProxy<SpotResource>>& spotNodes) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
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
