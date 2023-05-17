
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
  //空格后开始到=为key，""中的值为value
  std::unordered_map<std::string, std::string> result;
  std::size_t leftPos = 0;
  std::size_t rightPos = 0;
  while (leftPos <= rightPos) {
    leftPos = source.find(' ', rightPos);
    if (leftPos == std::string::npos) break;
    rightPos = source.find('=', leftPos + 1);
    if (rightPos == std::string::npos) break;

    std::string attrKey = source.substr(leftPos + 1, rightPos - leftPos - 1);

    leftPos = source.find('"', rightPos + 1);
    if (leftPos == std::string::npos) break;
    rightPos = source.find('"', leftPos + 1);
    if (rightPos == std::string::npos) break;

    std::string attrValue = source.substr(leftPos + 1, rightPos - leftPos - 1);
    result.emplace(attrKey, attrValue);
  }

  return result;
}

std::string EscapeXML(const std::string& str) {
  // TODO优化替换算法
  std::string result;
  for (const char ch : str) {
    switch (ch) {
      case '&':
        result += "&amp;";
        break;
      case '<':
        result += "&lt;";
        break;
      case '>':
        result += "&gt;";
        break;
      case '"':
        result += "&quot;";
        break;
      case '\'':
        result += "&apos;";
        break;
      default:
        result += ch;
        break;
    }
  }
  return result;
}

std::string UnescapeXML(const std::string& str) {
  // TODO优化替换算法
  std::string result;
  for (size_t i = 0; i < str.size(); i++) {
    if (str[i] == '&') {  // 找到一个转义序列
      size_t j = i + 1;
      while (j < str.size() && str[j] != ';') j++;  // 找到序列的结束位置
      if (j == str.size()) {                        // 没有找到序列的结束位置
        result += str.substr(i);                    // 将剩余的字符串添加到结果中
        break;
      }
      std::string seq = str.substr(i, j - i + 1);  // 提取转义序列
      i = j;                                       // 更新下一个字符的位置
      // 检查转义序列
      if (seq == "&amp;") {
        result += '&';
      } else if (seq == "&lt;") {
        result += '<';
      } else if (seq == "&gt;") {
        result += '>';
      } else if (seq == "&quot;") {
        result += '"';
      } else if (seq == "&apos;") {
        result += '\'';
      } else {
        result += seq;  // 如果无法识别转义序列，则将其添加到结果中
      }
    } else {
      result += str[i];  // 将非转义字符添加到结果中
    }
  }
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