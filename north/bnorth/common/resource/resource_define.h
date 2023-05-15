#pragma once

namespace xbrother {
namespace xboard {
//资源名（运营商独有的不应在此定义
class ResourceLabel {
 public:
  constexpr static const char *RESOURCE_KEY = "resKey";
  constexpr static const char *DEVICE = "device";
  constexpr static const char *SPOT_STORED = "spotStored";
  constexpr static const char *SPOT_TEMP = "spotTemp";
  constexpr static const char *THIRD_DID = "thirdDid";
  constexpr static const char *SPID = "SPID";
  constexpr static const char *RESOURCE_ID = "resourceID";
};

}  // namespace xboard
}  // namespace xbrother