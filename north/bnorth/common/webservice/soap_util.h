
#pragma once

#include <nlohmann/json.hpp>
#include <unordered_map>

#include "soap_define.h"

namespace xbrother {
namespace xboard {

//获取当前的格式化时间
std::string GetCurrentTime(const char* format = "%Y-%m-%d %H:%M:%S");

//获取给出时间到现在已经花费的时间(分钟)
int GetTimeSpent(const std::string& timeStr, const char* format = "%Y-%m-%d %H:%M:%S");

//获取一个XML节点中的属性键值对
std::unordered_map<std::string, std::string> GetXMLAttributes(const std::string& source);

//
void LoadServerConfFromJSON(const nlohmann::json& sourceJson, SoapServerConf& serverCfg);

}  // namespace xboard
}  // namespace xbrother