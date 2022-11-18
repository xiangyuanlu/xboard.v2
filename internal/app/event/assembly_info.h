#pragma once

#include <string>

#include "internal/app/event/event_struct.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

struct BaseRuleInfo {
  int level;
  float threshold;
  string ruleID;
  string name;
  string type;
};

class AssemblyInfo {
 public:
  static void AssemblyBaseInfo(const SpotValue &spot, EventInfo &eventInfo,
                               const BaseRuleInfo &base);
  static void AssemblyStatusEventInfo(const SpotValue &spot,
                                      EventInfo &eventInfo,
                                      const BaseRuleInfo &base);
  static void AssemblyLoseEventInfo(const SpotValue &spot, EventInfo &eventInfo,
                                    const BaseRuleInfo &base);
  static void AssemblyThresholdEventInfo(const SpotValue &spot,
                                         EventInfo &eventInfo,
                                         const BaseRuleInfo &base);
  static void AssemblyChangeEventInfo(const SpotValue &spot,
                                      EventInfo &eventInfo,
                                      const BaseRuleInfo &base);
};

}  // namespace xboard
}  // namespace xbrother
