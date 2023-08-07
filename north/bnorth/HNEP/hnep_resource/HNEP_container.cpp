#include "HNEP_container.h"

namespace xbrother {
namespace xboard {

bool ResourceIDContainer::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  if (!spotNode.spotData.spotValuePtr) return false;
  m_resourceID = spotNode.resourceID;
  return true;
}

}  // namespace xboard
}  // namespace xbrother