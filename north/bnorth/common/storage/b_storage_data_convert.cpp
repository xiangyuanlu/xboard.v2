#include "b_storage_data_convert.h"

namespace xbrother {
namespace xboard {

void StorageDataConvert::BStorageRule2Json(const BStorageRule &objRule, std::string &strRule) {
  nlohmann::json js;
  js["reid"] = objRule.reId;
  js["ruleId"] = objRule.ruleId;
  js["absoluteVal"] = objRule.absoluteVal;
  js["percentVal"] = objRule.percentVal;
  js["intervalVal"] = objRule.intervalVal;
  js["storageReftime"] = objRule.storageReftime;
  js["SUID"] = objRule.SUID;
  js["SPName"] = objRule.SPName;
  js["SPID"] = objRule.SPID;
  js["SPType"] = objRule.SPType;
  js["deviceName"] = objRule.deviceName;
  js["deviceId"] = objRule.deviceId;

  strRule = js.dump();
}
void StorageDataConvert::Json2BStorageRule(const std::string &strRule, BStorageRule &objRule) {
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
  if (js.contains("SPType")) {
    objRule.SPType = js["SPType"].get<std::string>();
  }
  if (js.contains("deviceName")) {
    objRule.deviceName = js["deviceName"].get<std::string>();
  }
  if (js.contains("deviceId")) {
    objRule.deviceId = js["deviceId"].get<std::string>();
  }
}

void StorageDataConvert::BitchBStorage2Json(const BStorageRule &objRule, nlohmann::json &ruleMap) {
  nlohmann::json js;
  nlohmann::json jsRule;
  js["reid"] = objRule.reId;
  jsRule["ruleId"] = objRule.ruleId;
  jsRule["absoluteVal"] = objRule.absoluteVal;
  jsRule["percentVal"] = objRule.percentVal;
  jsRule["intervalVal"] = objRule.intervalVal;
  jsRule["storageReftime"] = objRule.storageReftime;
  jsRule["SUID"] = objRule.SUID;
  jsRule["SPName"] = objRule.SPName;
  jsRule["SPID"] = objRule.SPID;
  jsRule["SPType"] = objRule.SPType;
  jsRule["deviceName"] = objRule.deviceName;
  jsRule["deviceId"] = objRule.deviceId;
  js["rule"] = jsRule.dump();
  ruleMap.push_back(js);
}

// calss CTCCStorageDataConvert
void CTCCStorageDataConvert::ResourceData2StorageRule(const ResourceData &objRule, BStorageRule &storageRule) {
  storageRule.SUID = objRule.SUID;
  storageRule.reId = objRule.resourceID;
  storageRule.ruleId = objRule.deviceID + "-" + objRule.SPID;
  storageRule.absoluteVal = atof(objRule.absoluteVal.c_str());
  storageRule.intervalVal = atof(objRule.period.c_str());
  storageRule.percentVal = atof(objRule.relativeVal.c_str());
  storageRule.storageReftime = "";
  storageRule.SPID = objRule.SPID;
  storageRule.SPName = objRule.SPName;
  storageRule.SPType = objRule.SPType;
  storageRule.deviceId = objRule.deviceID;
  storageRule.deviceName = objRule.deviceName;
}

// void StorageDataConvert::Resource2StorageJson(const ResourceData &resourceData, nlohmann::json &ruleMap) {
//   nlohmann::json js;
//   nlohmann::json jsRule;
//   js["reId"] = resourceData.resourceID;
//   jsRule["ruleId"] = resourceData.deviceID + "-" + resourceData.SPID;
//   jsRule["type"] = atoi(resourceData.SPType.c_str());
//   jsRule["absoluteVal"] = atof(resourceData.absoluteVal.c_str());
//   jsRule["percentVal"] = atof(resourceData.relativeVal.c_str());
//   jsRule["intervalVal"] = atof(resourceData.period.c_str());
//   jsRule["storageReftime"] = "";
//   jsRule["SUID"] = resourceData.SUID;
//   jsRule["SPName"] = resourceData.SPName;
//   jsRule["SPID"] = resourceData.SPID;
//   jsRule["deviceName"] = resourceData.deviceName;
//   jsRule["deviceId"] = resourceData.deviceID;
//   js["rule"] = jsRule.dump();
//   ruleMap.push_back(js);
// }

}  // namespace xboard
}  // namespace xbrother