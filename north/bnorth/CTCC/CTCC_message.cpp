#include "CTCC_message.h"

namespace xbrother {
namespace xboard {

bool DeviceTSemaphores::Load(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  return true;
}

bool GetDataAckInfo::Load(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  return true;
}

}  // namespace xboard
}  // namespace xbrother