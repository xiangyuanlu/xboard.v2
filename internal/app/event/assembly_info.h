#pragma once

#include <nlohmann/json.hpp>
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

//字符串、json与对象之间的转换
class RuleFormatConversion {
 public:
  static void Str2MultipleObj(const std::string &jsRule, std::vector<JSRule> &vecRule);
  static std::string MultipleObj2Str(const std::vector<JSRule> &vecRule);
  static void Json2MultipleObj(const nlohmann::json &jsRule, std::vector<JSRule> &vecRule);
  static nlohmann::json MultipleObj2Json(const std::vector<JSRule> &vecRule);

  static void Str2SingleObj(const std::string &jsRule, JSRule &rule);
  static std::string SingleObj2Str(const JSRule &rule);
  static void Json2SingleObj(const nlohmann::json &jsRule, JSRule &rule);
  static nlohmann::json SingleObj2Json(const JSRule &rule);
};

}  // namespace xboard
}  // namespace xbrother
