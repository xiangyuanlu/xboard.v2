#include "CTCC_message.h"

namespace xbrother {
namespace xboard {

bool DeviceTSemaphores::LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  return true;
}

bool GetDataAckInfo::LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  return true;
}

bool GetDataAckInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  return true;
}

}  // namespace xboard
}  // namespace xbrother