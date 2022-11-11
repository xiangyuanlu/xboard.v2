#include "internal/app/event/change_event_plugin.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/sole.hpp"

namespace xbrother {
namespace xboard {
int ChangeEventPlugin::Process(const SpotValue& spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return RETURN_PASS;
  //第一次直接过
  if (m_lastValue.value.empty()) {
    m_lastValue = spot;
    return RETURN_PASS;
  }
  SpotValue lastVaule = m_lastValue;
  if (lastVaule.value == spot.value) {
    return RETURN_PASS;
  }

  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;

  state.status = Status::Born;
  state.description = "change";
  state.createtime = std::time(nullptr);
  state.snapshot = spot.value;
  // state.extends;

  resInfo.location = "Change";
  resInfo.locationDisplayName = "变化算法";
  resInfo.deviceType = "Change";
  resInfo.name = "变化算法";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.ruleId = m_changeRule.name;
  eventInfo.resourceId = spot.resource_id;
  eventInfo.roundCycle.push_back(state);
  eventInfo.lifeCycle.push_back(state);
  eventInfo.systemType = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.subCategory = SubCategory::RecoverableAlarm;
  eventInfo.produceReason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  std::cout << "make a change event:" << strUuid << std::endl;
  m_lastValue = spot;
  // EventOptionDBHelper::GetInstance()->GetOptionDB()->AddEvent(eventInfo);
  EventApp::GetInstance()->AddEvent(eventInfo);
  return 0;
}

int ChangeEventPlugin::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);
  m_changeRule.enable = true;
  m_changeRule.name = ruleJS["name"].get<string>();
  m_changeRule.displayName = ruleJS["display_name"].get<string>();
  m_changeRule.content = ruleJS["content_tpl"].get<string>();
  m_changeRule.level = ruleJS["level"].get<int>();
}
}  // namespace xboard
}  // namespace xbrother
