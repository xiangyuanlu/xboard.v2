#include "control_spot_container.h"

#include "CTC_center.h"

namespace xbrother {
namespace xboard {

bool DOContainer::Load(const SpotProxy<SpotResource>& spotNode) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  m_resourceID = spotNode.resourceID;
  m_DOValue = spotNode.spotData.spotMessage[spotIndexer.mapperValue()];
  return true;
}

bool AOContainer::Load(const SpotProxy<SpotResource>& spotNode) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  m_resourceID = spotNode.resourceID;
  m_currentValue = spotNode.spotData.spotValuePtr->spotValue.value;
  return true;
}

}  // namespace xboard
}  // namespace xbrother