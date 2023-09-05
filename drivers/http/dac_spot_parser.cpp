#include "dac_spot_parser.h"

#include <absl/strings/str_split.h>
#include <nlohmann/json.hpp>

DacSpotParser::DacSpotParser(std::shared_ptr<Spot> spot, std::string &parseParam) : spot_(spot), parseParam_(parseParam)
{

}

bool DacSpotParser::Parse(const unsigned char *data, size_t size, std::variant<int64_t, double, std::string> &value) {
  std::vector<std::string_view> params = absl::StrSplit(parseParam_, absl::ByAnyChar(R"((,)-（，）"“”)"), absl::SkipEmpty());
  if (params.size() == 0 || params[0] != "DacJsonParse") {
    return false;
  }

  std::string jsonData;
  for (int i = 0; i < size; i++) {
    jsonData += data[i];
  }
  // 如果没指定解析项，则返回整个json
  if (params.size() == 1) {
    value = jsonData;
    return true;
  }
  auto param = params[1];

  nlohmann::json js;
  try {
    js = nlohmann::json::parse(jsonData);
  } catch (const std::exception &e) {
    value = "json format error";
    return false;
  }

  int64_t resInt = 0;
  if (param.find("swipe") != std::string::npos) { // 刷卡时间
    auto recordJs = js["data"]["record"];
    if (recordJs.size() > 0) {
      auto lastRecordJs = recordJs[recordJs.size() - 1];
      auto time = lastRecordJs["time"].get<std::string>();
      if (param == "swipe_time_year") { // 年
        value = time.substr(0, 4);
      } else if (param == "swipe_time_month") { // 月
        value = time.substr(5, 2);
      } else if (param == "swipe_time_day") { // 日
        value = time.substr(8, 2);
      } else if (param == "swipe_time_hour") { // 时
        value = time.substr(11, 2);
      } else if (param == "swipe_time_minute") { // 分
        value = time.substr(14, 2);
      } else if (param == "swipe_time_month") { // 秒
        value = time.substr(17, 2);
      } else if (param == "swipe_type") { // 刷卡标志
        resInt = lastRecordJs["type"].get<int>();
        value = resInt;
      } else if (param == "swipe_direction") { // 进出门标志
        resInt = lastRecordJs["direction"].get<int>();
        value = resInt;
      }
    } else {
      auto spot = spot_.lock();
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      value = spot->lastValue_;
    }
  } else if (param.find("dac_time") != std::string::npos) { // 门禁时间
    auto time = js["data"]["current_time"].get<std::string>();
    if (param == "dac_time_year") {
      value = time.substr(0, 4);
    } else if (param == "dac_time_month") {
      value = time.substr(4, 2);
    } else if (param == "dac_time_day") {
      value = time.substr(6, 2);
    } else if (param == "dac_time_hour") {
      value = time.substr(9, 2);
    } else if (param == "dac_time_minute") {
      value = time.substr(11, 2);
    } else if (param == "dac_time_second") {
      value = time.substr(13, 2);
    }
  } else if (param == "invalid_card_alarm" || param == "expired_card_alarm" || param == "illegal_card_alarm") {  // 门禁卡告警
    auto recordJs = js["data"]["record"];
    if (recordJs.size() > 0) {
      auto lastRecordJs = recordJs[recordJs.size() - 1];
      auto type = lastRecordJs["type"].get<int>();
      resInt = (type == -2 || type == -1) ? 1 : 0;
      value = resInt;
    } else {
      auto spot = spot_.lock();
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      value = spot->lastValue_;
    }
  } else if (param == "door_contact_alarm" || param == "door_lock_alarm" || param == "abnormal_open_alarm") { // 门禁告警
    auto alarmJs = js["data"]["alarm"];
    if (alarmJs.size() > 0) {
      auto lastAlarmJs = alarmJs[alarmJs.size() - 1];
      auto type = lastAlarmJs["type"].get<int>();
      if (param == "abnormal_open_alarm") {
        resInt = type == 1 ? 1 : 0;
      } else {
        resInt = (type == 0 || type == 2 || type == 3) ? 1 : 0;
      }
      value = resInt;
    } else {
      auto spot = spot_.lock();
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      value = spot->lastValue_;
    }
  } else if (param == "door_contact_state" || param == "door_lock_state") { // 门磁/门锁状态
    auto doorStateJs = js["data"];
    if (doorStateJs.size() > 0) {
      for (const auto& dsJs : doorStateJs) {
        auto state = dsJs["state"].get<int>();
        auto status = dsJs["status"].get<int>();
        if (state == 0 /*打开*/ || status == 1 /*常开*/) {
          resInt = 1;
          break;
        }
      }
    }
    value = resInt;
  }
  return true;
}