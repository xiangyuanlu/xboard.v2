#include "internal/app/event/assembly_info.h"

#include <ctime>

#include "internal/app/event/event_app.h"
#include "pkg/util/uuid/sole.hpp"

namespace xbrother {
namespace xboard {
void AssemblyInfo::AssemblyBaseInfo(const SpotValue &spot, EventInfo &eventInfo, const EventBaseInfo &base) {
  EventResourceInfo spotRescoure;
  EventApp::GetInstance()->GetSpotManager()->GetResourceInfo(spot.resource_id, spotRescoure);
  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'), strUuid.end());

  // State state;
  eventInfo.state.createtime = std::time(nullptr);             //产生时间
  eventInfo.state.confrimtime = 0;                             //确认时间
  eventInfo.state.processor = "";                              //处理人
  eventInfo.state.recovetime = 0;                              //恢复时间
  eventInfo.state.description = "";                            //确认描述
  eventInfo.state.snapshot = spot.value;                       //触发值
  eventInfo.state.threshold = std::to_string(base.threshold);  //告警阈值
  eventInfo.state.status = base.status;                        //确认状态(产生或者恢复)
  if (base.status == Status::Recover) eventInfo.state.recovetime = std::time(nullptr);

  // event
  eventInfo.resourceId = spot.resource_id;  //测点id
  eventInfo.level = base.level;             //告警等级
  eventInfo.guid = strUuid;                 //事件uuid
  eventInfo.ruleId = base.ruleID;           //规则id
  eventInfo.type = base.type;               //告警类型

  eventInfo.systemType = "au02";
  eventInfo.category = Category::Alarm;
  eventInfo.subCategory = SubCategory::RecoverableAlarm;
  eventInfo.produceReason = ProduceReason::ProduceReasonUnknown;
  if (base.description.empty()) {  //告警描述 //{测点名称}{告警类型}
    std::string typeName = EventApp::GetInstance()->GetAlarmTypeName(eventInfo.type);
    eventInfo.description = spotRescoure.spotName + typeName;
  } else {
    eventInfo.description = base.description;
  }
  eventInfo.suggest = "";
  eventInfo.labels = "";
  eventInfo.number = base.number;  // B接口的
  eventInfo.extends = base.extends;

  // ResourceInfo
  eventInfo.resourceInfo.location = spotRescoure.local;  //告警位置（设备名字+上级名字）
  eventInfo.resourceInfo.locationDisplayName = "";
  eventInfo.resourceInfo.deviceID = spotRescoure.deviceID;
  eventInfo.resourceInfo.name = spotRescoure.deviceName;  //监控对象（设备名字）
}

void AssemblyInfo::AssemblyStatusEventInfo(const SpotValue &spot, EventInfo &eventInfo, const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

void AssemblyInfo::AssemblyLoseEventInfo(const SpotValue &spot, EventInfo &eventInfo, const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

void AssemblyInfo::AssemblyThresholdEventInfo(const SpotValue &spot, EventInfo &eventInfo, const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

void AssemblyInfo::AssemblyChangeEventInfo(const SpotValue &spot, EventInfo &eventInfo, const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

//多个规则对象和json、字符串转换
void RuleFormatConversion::Str2MultipleObj(const std::string &jsRule, std::vector<JSRule> &vecRules) {
  nlohmann::json vecRuleJs = nlohmann::json::parse(jsRule);
  Json2MultipleObj(vecRuleJs, vecRules);
}

std::string RuleFormatConversion::MultipleObj2Str(const std::vector<JSRule> &vecRule) {
  nlohmann::json js = MultipleObj2Json(vecRule);
  return js.dump();
}

void RuleFormatConversion::Json2MultipleObj(const nlohmann::json &jsRule, std::vector<JSRule> &vecRule) {
  if (jsRule.is_discarded()) {
    return;
  }
  for (const auto &ruleJs : jsRule.items()) {
    JSRule objRule;
    Json2SingleObj(ruleJs.value(), objRule);
    vecRule.push_back(objRule);
  }
}
nlohmann::json RuleFormatConversion::MultipleObj2Json(const std::vector<JSRule> &vecRule) {
  nlohmann::json vecRuleJs = nlohmann::json::array();
  for (const auto &rule : vecRule) {
    nlohmann::json ruleJs;
    ruleJs = SingleObj2Json(rule);
    vecRuleJs.push_back(ruleJs);
  }
  return vecRuleJs;
}

//单个规则对象和json、字符串转换
void RuleFormatConversion::Str2SingleObj(const std::string &jsRule, JSRule &rule) {
  nlohmann::json js = nlohmann::json::parse(jsRule);
  Json2SingleObj(js, rule);
}
std::string RuleFormatConversion::SingleObj2Str(const JSRule &rule) {
  nlohmann::json js = SingleObj2Json(rule);
  return js.dump();
}
void RuleFormatConversion::Json2SingleObj(const nlohmann::json &jsRule, JSRule &rule) {
  if (jsRule.is_discarded()) {
    return;
  }
  if (jsRule.contains("name")) {
    rule.id = jsRule["name"].get<std::string>();
  }
  if (jsRule.contains("display_name")) {
    rule.name = jsRule["display_name"].get<std::string>();
  }
  if (jsRule.contains("type")) {
    rule.type = jsRule["type"].get<std::string>();
  }
  if (jsRule.contains("payload")) {
    rule.payload = jsRule["payload"].get<std::string>();
  }
  if (jsRule.contains("sources")) {
    rule.sources = jsRule["sources"].get<std::string>();
  }
  if (jsRule.contains("create_time")) {
    rule.createTime = jsRule["create_time"].get<int64_t>();
  }
  if (jsRule.contains("update_time")) {
    rule.updateTime = jsRule["update_time"].get<int64_t>();
  }
  if (jsRule.contains("delete_time")) {
    rule.deleteTime = jsRule["delete_time"].get<int64_t>();
  }
  if (jsRule.contains("option")) {
    rule.option = jsRule["option"].get<std::string>();
  }
  if (jsRule.contains("reserved")) {
    rule.reserved = jsRule["reserved"].get<std::string>();
  }
}
nlohmann::json RuleFormatConversion::SingleObj2Json(const JSRule &rule) {
  nlohmann::json ruleJs;
  ruleJs = {{"name", rule.id},
            {"type", rule.type},
            {"payload", rule.payload},
            {"display_name", rule.name},
            {"create_time", rule.createTime},
            {"update_time", rule.updateTime},
            {"delete_time", rule.deleteTime},
            {"sources", rule.sources},
            {"option", rule.option},
            {"reserved", rule.reserved}};

  return ruleJs;
}

}  // namespace xboard
}  // namespace xbrother
