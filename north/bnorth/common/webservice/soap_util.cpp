
#include "soap_util.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace xbrother {
namespace xboard {

std::string GetCurrentTime(const char* format) {
  auto now = std::chrono::system_clock::now();
  auto now_c = std::chrono::system_clock::to_time_t(now);
  std::stringstream ss;
  ss << std::put_time(std::localtime(&now_c), format);
  return ss.str();
}

int GetTimeSpent(const std::string& timeStr, const char* format) {
  std::tm tm = {};
  std::istringstream ss(timeStr);
  ss >> std::get_time(&tm, format);
  auto time_point = std::chrono::system_clock::from_time_t(std::mktime(&tm));
  auto diff = std::chrono::system_clock::now() - time_point;
  return int(std::chrono::duration_cast<std::chrono::minutes>(diff).count());
}

std::unordered_map<std::string, std::string> GetXMLAttributes(const std::string& source) {
  std::unordered_map<std::string, std::string> result;
  return result;
}

rapidxml::xml_node<char>* GetDeepestNode(rapidxml::xml_node<char>* node) {
  while (node) {
    auto tempNode = node->first_node();
    if (!tempNode) break;
    node = node->last_node();
  }
  return node;
}

bool LoadServerConfFromJSON(const nlohmann::json& sourceJson, SoapServerConf& serverCfg) {
  try {
    serverCfg.address = sourceJson[SOAP_SERVER_ADDRESS];
    serverCfg.port = sourceJson[SOAP_SERVER_PORT];
    serverCfg.password = sourceJson[SOAP_SERVER_PASSWORD];
    serverCfg.msgTempConf.inputTemplate = sourceJson[SOAP_INPUT_TEMPLATE];
    serverCfg.msgTempConf.outputTemplate = sourceJson[SOAP_OUTPUT_TEMPLATE];
    // TODO读取白名单
    serverCfg.whiteList.clear();
    serverCfg.whiteList.emplace_back("0.0.0.0");
  } catch (...) {
    return false;
  }
  return true;
}

}  // namespace xboard
}  // namespace xbrother