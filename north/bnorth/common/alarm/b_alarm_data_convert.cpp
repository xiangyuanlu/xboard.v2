#include "b_alarm_data_convert.h"

#include <ctime>

namespace xbrother {
namespace xboard {

// class AlarmDataConvert
void AlarmDataConvert::BAlarmRule2Json(const BAlarmRule &objRule, std::string &strRule) {
  //静态阈值算法
  nlohmann::json js;
  nlohmann::json thresholdPayload;
  nlohmann::json vecRuleJs = nlohmann::json::array();
  js["name"] = objRule.ruleId;
  js["type"] = "ThresholdRule";
  js["display_name"] = objRule.name;
  js["description"] = objRule.desc;
  js["create_time"] = std::time(nullptr);
  js["update_time"] = 0;
  js["delete_time"] = 0;
  js["option"] = objRule.option;
  js["sources"] = "B";
  //          "payload":
  //          "{\"name\":\"5\",\"display_name\":\"阈值算法\",\"level\":2,\"content_tpl\":\"温度过高\",\"trigger_operator\":4,
  // \"trigger_threshold\":0,\"trigger_time\":5,\"recover_operator\":4,\"recover_threshold\":0,\"recover_time\":5}",
  thresholdPayload["name"] = objRule.ruleId;
  thresholdPayload["display_name"] = objRule.name;
  thresholdPayload["level"] = objRule.alarmLevel;
  thresholdPayload["content_tpl"] = objRule.desc;
  ThresholdOperator op, recoveOp;
  String2Op(objRule.alarmOperator, op);
  GetContraryOp(op, recoveOp);
  thresholdPayload["trigger_operator"] = op;
  thresholdPayload["recover_operator"] = recoveOp;

  thresholdPayload["trigger_threshold"] = objRule.alarmthreshold;
  thresholdPayload["trigger_time"] = objRule.startDelay;
  thresholdPayload["recover_threshold"] = objRule.recovethreshold;
  thresholdPayload["recover_time"] = objRule.endDelay;
  js["payload"] = thresholdPayload.dump();
  vecRuleJs.push_back(js);

  strRule = vecRuleJs.dump();
}

void AlarmDataConvert::Json2BAlarmRule(const std::string &strRule, BAlarmRule &objRule) {
  nlohmann::json js = nlohmann::json::parse(strRule);
  if (js.is_discarded()) {
    return;
  }
  JSRule rule;
  ThresholdRule thresholdRule;
  for (const auto &ruleJs : js.items()) {
    auto jsRule = ruleJs.value();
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
    if (jsRule.contains("createTime")) {
      rule.createTime = jsRule["createTime"].get<int64_t>();
    }
    if (jsRule.contains("updateTime")) {
      rule.updateTime = jsRule["updateTime"].get<int64_t>();
    }
    if (jsRule.contains("deleteTime")) {
      rule.deleteTime = jsRule["deleteTime"].get<int64_t>();
    }
    if (jsRule.contains("option")) {
      rule.option = jsRule["option"].get<std::string>();
    }
    if (!rule.payload.empty()) {
      nlohmann::json payloadJs = nlohmann::json::parse(rule.payload);
      //          "payload":
      //          "{\"name\":\"5\",\"display_name\":\"阈值算法\",\"level\":2,\"content_tpl\":\"温度过高\",\"trigger_operator\":4,
      // \"trigger_threshold\":0,\"trigger_time\":5,\"recover_operator\":4,\"recover_threshold\":0,\"recover_time\":5}",
      if (payloadJs.contains("name")) {
        thresholdRule.id = payloadJs["name"].get<std::string>();
      }
      if (payloadJs.contains("display_name")) {
        thresholdRule.displayName = payloadJs["display_name"].get<std::string>();
      }
      if (payloadJs.contains("level")) {
        thresholdRule.level = payloadJs["level"].get<int>();
      }
      if (payloadJs.contains("content_tpl")) {
        thresholdRule.content = payloadJs["content_tpl"].get<std::string>();
      }
      if (payloadJs.contains("trigger_operator")) {  //告警操作符号
        thresholdRule.op = ThresholdOperator(payloadJs["trigger_operator"].get<int>());
      }
      if (payloadJs.contains("trigger_threshold")) {
        thresholdRule.alrmvalue = payloadJs["trigger_threshold"].get<float>();
      }
      if (payloadJs.contains("trigger_time")) {
        thresholdRule.twinkleTime = payloadJs["trigger_time"].get<int>();
      }
      if (payloadJs.contains("recover_operator")) {
        thresholdRule.recoverop = ThresholdOperator(payloadJs["recover_operator"].get<int>());
      }
      if (payloadJs.contains("recover_threshold")) {
        thresholdRule.recovervalue = payloadJs["recover_threshold"].get<float>();
      }
      if (payloadJs.contains("recover_time")) {
        thresholdRule.continuousTime = payloadJs["recover_time"].get<int>();
      }
    }
    break;
  }

  Op2String(thresholdRule.op, objRule.alarmOperator);
  Op2String(thresholdRule.recoverop, objRule.recoverOperator);
  objRule.ruleId = thresholdRule.id;
  objRule.alarmLevel = thresholdRule.level;
  objRule.alarmthreshold = thresholdRule.alrmvalue;
  objRule.recovethreshold = thresholdRule.recovervalue;
  objRule.startDelay = thresholdRule.twinkleTime;
  objRule.endDelay = thresholdRule.continuousTime;
  objRule.option = rule.option;
  objRule.desc = thresholdRule.content;
}

void AlarmDataConvert::String2Op(const std::string &strOp, ThresholdOperator &op) {
  if (strOp == ">") {
    op = ThresholdOperator::Gt;
  } else if (strOp == ">=") {
    op = ThresholdOperator::Ge;
  } else if (strOp == "<") {
    op = ThresholdOperator::Lt;
  } else if (strOp == "<=") {
    op = ThresholdOperator::Le;
  } else if (strOp == "==") {
    op = ThresholdOperator::Eq;
  } else if (strOp == "!=") {
    op = ThresholdOperator::Ne;
  }
}
void AlarmDataConvert::Op2String(const ThresholdOperator &op, std::string &strOp) {
  if (op == ThresholdOperator::Gt) {
    strOp = ">";
  } else if (op == ThresholdOperator::Ge) {
    strOp = ">=";
  } else if (op == ThresholdOperator::Lt) {
    strOp = "<";
  } else if (op == ThresholdOperator::Le) {
    strOp = "<=";
  } else if (op == ThresholdOperator::Eq) {
    strOp = "==";
  } else if (op == ThresholdOperator::Ne) {
    strOp = "!=";
  }
}

void AlarmDataConvert::GetContraryOp(const ThresholdOperator &op, ThresholdOperator &contraryOp) {
  if (op == ThresholdOperator::Gt) {
    contraryOp = ThresholdOperator::Le;
  } else if (op == ThresholdOperator::Ge) {
    contraryOp = ThresholdOperator::Lt;
  } else if (op == ThresholdOperator::Lt) {
    contraryOp = ThresholdOperator::Ge;
  } else if (op == ThresholdOperator::Le) {
    contraryOp = ThresholdOperator::Gt;
  } else if (op == ThresholdOperator::Eq) {
    contraryOp = ThresholdOperator::Ne;
  } else if (op == ThresholdOperator::Ne) {
    contraryOp = ThresholdOperator::Eq;
  }
}

void AlarmDataConvert::GetContraryOpString(const std::string &strOp, std::string &strContraryOp) {
  if (strOp == ">") {
    strContraryOp = "<=";
  } else if (strOp == ">=") {
    strContraryOp = "<";
  } else if (strOp == "<") {
    strContraryOp = ">=";
  } else if (strOp == "<=") {
    strContraryOp = ">";
  } else if (strOp == "==") {
    strContraryOp = "!=";
  } else if (strOp == "!=") {
    strContraryOp = "==";
  }
}

void AlarmDataConvert::BitchBAlarmRule2Json(const BAlarmRule &objRule, nlohmann::json &ruleMap) {
  nlohmann::json js;
  nlohmann::json thresholdPayload;
  nlohmann::json vecRuleJs = nlohmann::json::array();
  js["name"] = objRule.ruleId;
  js["type"] = "ThresholdRule";
  js["display_name"] = objRule.name;
  js["description"] = objRule.desc;
  js["create_time"] = std::time(nullptr);
  js["update_time"] = 0;
  js["delete_time"] = 0;
  js["option"] = objRule.option;
  js["sources"] = "B";
  //          "payload":
  //          "{\"name\":\"5\",\"display_name\":\"阈值算法\",\"level\":2,\"content_tpl\":\"温度过高\",\"trigger_operator\":4,
  // \"trigger_threshold\":0,\"trigger_time\":5,\"recover_operator\":4,\"recover_threshold\":0,\"recover_time\":5}",
  thresholdPayload["name"] = objRule.ruleId;
  thresholdPayload["display_name"] = objRule.name;
  thresholdPayload["level"] = objRule.alarmLevel;
  thresholdPayload["content_tpl"] = objRule.desc;
  ThresholdOperator op, recoveOp;
  String2Op(objRule.alarmOperator, op);
  GetContraryOp(op, recoveOp);
  thresholdPayload["trigger_operator"] = op;
  thresholdPayload["recover_operator"] = recoveOp;

  thresholdPayload["trigger_threshold"] = objRule.alarmthreshold;
  thresholdPayload["trigger_time"] = objRule.startDelay;
  thresholdPayload["recover_threshold"] = objRule.recovethreshold;
  thresholdPayload["recover_time"] = objRule.endDelay;
  js["payload"] = thresholdPayload.dump();
  vecRuleJs.push_back(js);
  ruleMap.push_back(vecRuleJs);
}

// class CTCCAlarmDataConvert
void CTCCAlarmDataConvert::Resource2BAlarmRule(const ResourceData &resourceData, BAlarmRule &objRule) {
  objRule.ruleId = resourceData.deviceID + "-" + resourceData.SPID;
  objRule.alarmType = "Threshold";
  objRule.alarmLevel = atoi(resourceData.alarmLevel.c_str());
  objRule.name = resourceData.SPName;
  objRule.desc = resourceData.SpNiceName;
  objRule.alarmOperator = resourceData.operators;
  AlarmDataConvert::GetContraryOpString(objRule.alarmOperator, objRule.recoverOperator);

  objRule.option = resourceData.optionID;
  objRule.alarmthreshold = atof(resourceData.alarmThreshold.c_str());
  objRule.recovethreshold = atof(resourceData.alarmThreshold.c_str());
  objRule.hysteresis = atof(resourceData.hysteresis.c_str());
  objRule.startDelay = atoi(resourceData.startDelay.c_str());
  objRule.endDelay = atoi(resourceData.endDelay.c_str());
}

// void AlarmDataConvert::Resource2CTCCAlarmRule(const ResourceData &resourceData, nlohmann::json &ruleMap) {
//   nlohmann::json js;
//   nlohmann::json oneReRule;
//   nlohmann::json thresholdPayload;
//   nlohmann::json vecRuleJs = nlohmann::json::array();
//   oneReRule["reid"] = resourceData.resourceID;
//   js["name"] = resourceData.deviceID + "-" + resourceData.SPID;
//   js["type"] = "ThresholdRule";
//   js["display_name"] = resourceData.SPName;
//   js["description"] = resourceData.SpNiceName;
//   js["create_time"] = std::time(nullptr);
//   js["update_time"] = 0;
//   js["delete_time"] = 0;
//   js["option"] = resourceData.optionID;
//   js["sources"] = "B";
//   thresholdPayload["name"] = resourceData.deviceID + "-" + resourceData.SPID;
//   thresholdPayload["display_name"] = resourceData.SPName;
//   thresholdPayload["level"] = atoi(resourceData.alarmLevel.c_str());
//   thresholdPayload["content_tpl"] = resourceData.SPName;
//   ThresholdOperator op, recoveOp;
//   String2Op(resourceData.operators, op);
//   GetContraryOp(op, recoveOp);
//   thresholdPayload["trigger_operator"] = op;
//   thresholdPayload["recover_operator"] = recoveOp;

//   thresholdPayload["trigger_threshold"] = atof(resourceData.alarmThreshold.c_str());
//   thresholdPayload["trigger_time"] = atoi(resourceData.startDelay.c_str());
//   thresholdPayload["recover_threshold"] = atof(resourceData.alarmThreshold.c_str());
//   thresholdPayload["recover_time"] = atoi(resourceData.endDelay.c_str());
//   js["payload"] = thresholdPayload.dump();
//   vecRuleJs.push_back(js);
//   oneReRule["rule"] = vecRuleJs;
//   ruleMap.push_back(oneReRule);
// }

}  // namespace xboard
}  // namespace xbrother