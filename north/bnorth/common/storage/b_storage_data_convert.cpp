#include "b_storage_data_convert.h"

#include <nlohmann/json.hpp>

namespace xbrother {
namespace xboard {
StorageDataConvert::StorageDataConvert() {}
StorageDataConvert::~StorageDataConvert() {}

void StorageDataConvert::Storage2Json(const StorageRule &objRule, std::string &strRule) {
  nlohmann::json js;
  js["reId"] = objRule.reId;
  js["ruleId"] = objRule.ruleId;
  js["type"] = objRule.type;
  js["absoluteVal"] = objRule.absoluteVal;
  js["percentVal"] = objRule.percentVal;
  js["intervalVal"] = objRule.intervalVal;
  js["storageReftime"] = objRule.storageReftime;
  strRule = js.dump();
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
}

}  // namespace xboard
}  // namespace xbrother