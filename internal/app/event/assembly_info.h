#pragma once

#include <string>

#include "internal/app/event/event_struct.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

struct EventBaseInfo {
  Level level;
  float threshold;
  string ruleID;
  // string name;
  Type type;
  string description;
  Status status;
};

class AssemblyInfo {
 public:
  static void AssemblyBaseInfo(const SpotValue &spot, EventInfo &eventInfo,
                               const EventBaseInfo &base);
  static void AssemblyStatusEventInfo(const SpotValue &spot,
                                      EventInfo &eventInfo,
                                      const EventBaseInfo &base);
  static void AssemblyLoseEventInfo(const SpotValue &spot, EventInfo &eventInfo,
                                    const EventBaseInfo &base);
  static void AssemblyThresholdEventInfo(const SpotValue &spot,
                                         EventInfo &eventInfo,
                                         const EventBaseInfo &base);
  static void AssemblyChangeEventInfo(const SpotValue &spot,
                                      EventInfo &eventInfo,
                                      const EventBaseInfo &base);
};

}  // namespace xboard
}  // namespace xbrother
