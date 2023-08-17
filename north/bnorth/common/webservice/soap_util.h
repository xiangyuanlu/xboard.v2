
#pragma once

#include <cinatra.hpp>
#include <nlohmann/json.hpp>
#include <unordered_map>

#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"

namespace xbrother {
namespace xboard {

//获取当前的格式化时间
std::string GetCurrentTime(const char* format = "%Y-%m-%d %H:%M:%S");

//获取给出时间到现在已经花费的时间，单位H,M,S
int GetTimeSpent(const std::string& timeStr, char timeUnit = 'M', const char* format = "%Y-%m-%d %H:%M:%S");

//获取一个XML节点中的属性键值对
std::unordered_map<std::string, std::string> GetXMLAttributes(const std::string& source);

std::vector<unsigned char> StringToUTF8(const std::string& str);

// XML转义
std::string EscapeXML(const std::string& str);

// XML反转义（人可以识别
std::string UnescapeXML(const std::string& str);

//将紧缩的xml字符串转化为具有结构的xml字符串
std::string RebuildXML(const std::string& str);

bool IPInWhiteList(const std::string& targetIP, const std::vector<std::string>& whiteList);

//校验给定的IP是否在IP地址范围内(matchIPRange形式:x.x.x.x/x)
bool IPInRange(const std::string& targetIP, const std::string& matchIPRange);

std::string GetRequestIP(cinatra::request& req);

//获取一个XML节点中最深的子结点
rapidxml::xml_node<char>* GetDeepestNode(rapidxml::xml_node<char>* node);

}  // namespace xboard
}  // namespace xbrother