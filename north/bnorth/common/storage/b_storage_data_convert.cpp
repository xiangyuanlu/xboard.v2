#include "b_storage_data_convert.h"

namespace xbrother {
namespace xboard {
StorageDataConvert::StorageDataConvert() {}
StorageDataConvert::~StorageDataConvert() {}

void StorageDataConvert::ResourceData2StorageRule(const ResourceData &objRule, StorageRule &storageRule) {
  storageRule.SUID = objRule.SUID;
  storageRule.reId = objRule.resourceID;
  storageRule.ruleId = objRule.deviceID + "-" + objRule.SPID;
  storageRule.absoluteVal = atof(objRule.absoluteVal.c_str());
  storageRule.intervalVal = atof(objRule.period.c_str());
  storageRule.percentVal = atof(objRule.relativeVal.c_str());
  storageRule.storageReftime = "";
  storageRule.type = atoi(objRule.SPType.c_str());
  storageRule.SPID = objRule.SPID;
  storageRule.SPName = objRule.SPName;
  storageRule.deviceId = objRule.deviceID;
  storageRule.deviceName = objRule.deviceName;
}

void StorageDataConvert::Storage2Json(const StorageRule &objRule, std::string &strRule) {
  nlohmann::json js;
  js["reId"] = objRule.reId;
  js["ruleId"] = objRule.ruleId;
  js["type"] = objRule.type;
  js["absoluteVal"] = objRule.absoluteVal;
  js["percentVal"] = objRule.percentVal;
  js["intervalVal"] = objRule.intervalVal;
  js["storageReftime"] = objRule.storageReftime;
  js["SUID"] = objRule.SUID;
  js["SPName"] = objRule.SPName;
  js["SPID"] = objRule.SPID;
  js["deviceName"] = objRule.deviceName;
  js["deviceId"] = objRule.deviceId;

  strRule = js.dump();
}

void StorageDataConvert::Resource2JRules(const ResourceData &resourceData,
                                         std::vector<std::pair<std::string, std::string>> &rules) {
  nlohmann::json js;
  js["reId"] = resourceData.resourceID;
  js["ruleId"] = resourceData.deviceID + "-" + resourceData.SPID;
  js["type"] = atoi(resourceData.SPType.c_str());
  js["absoluteVal"] = atof(resourceData.absoluteVal.c_str());
  js["percentVal"] = atof(resourceData.relativeVal.c_str());
  js["intervalVal"] = atof(resourceData.period.c_str());
  js["storageReftime"] = "";
  js["SUID"] = resourceData.SUID;
  js["SPName"] = resourceData.SPName;
  js["SPID"] = resourceData.SPID;
  js["deviceName"] = resourceData.deviceName;
  js["deviceId"] = resourceData.deviceID;
  rules.push_back({resourceData.resourceID, js.dump()});
}

void StorageDataConvert::Json2Storage(const std::string &strRule, StorageRule &objRule) {
  nlohmann::json js = nlohmann::json::parse(strRule);
  if (js.is_discarded()) {
    return;
  }
  if (js.contains("reId")) {
    objRule.reId = js["reId"].get<std::string>();
  }
  if (js.contains("signalNum")) {
    objRule.ruleId = js["ruleId"].get<int>();
  }
  if (js.contains("type")) {
    objRule.type = js["type"].get<int>();
  }
  if (js.contains("absoluteVal")) {
    objRule.absoluteVal = js["absoluteVal"].get<float>();
  }
  if (js.contains("percentVal")) {
    objRule.percentVal = js["percentVal"].get<float>();
  }
  if (js.contains("intervalVal")) {
    objRule.intervalVal = js["intervalVal"].get<float>();
  }
  if (js.contains("storageReftime")) {
    objRule.storageReftime = js["storageReftime"].get<std::string>();
  }
  if (js.contains("option")) {
    objRule.option = js["option"].get<std::string>();
  }

  if (js.contains("SUID")) {
    objRule.SUID = js["SUID"].get<std::string>();
  }
  if (js.contains("SPName")) {
    objRule.SPName = js["SPName"].get<std::string>();
  }
  if (js.contains("SPID")) {
    objRule.SPID = js["SPID"].get<std::string>();
  }
  if (js.contains("deviceName")) {
    objRule.deviceName = js["deviceName"].get<std::string>();
  }
  if (js.contains("deviceId")) {
    objRule.deviceId = js["deviceId"].get<std::string>();
  }
}

}  // namespace xboard
}  // namespace xbrother