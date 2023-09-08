
#include "soap_util.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"

namespace xbrother {
namespace xboard {

std::string GetCurrentTime(const char* format) {
  auto now = std::chrono::system_clock::now();
  auto now_c = std::chrono::system_clock::to_time_t(now);
  std::stringstream ss;
  ss << std::put_time(std::localtime(&now_c), format);
  return ss.str();
}

int GetTimeSpent(const std::string& timeStr, char timeUnit, const char* format) {
  std::tm tm = {};
  std::istringstream ss(timeStr);
  ss >> std::get_time(&tm, format);
  auto time_point = std::chrono::system_clock::from_time_t(std::mktime(&tm));
  auto diff = std::chrono::system_clock::now() - time_point;
  switch (timeUnit) {
    case 'S':
    case 's':
      return int(std::chrono::duration_cast<std::chrono::seconds>(diff).count());
    case 'M':
    case 'm':
      return int(std::chrono::duration_cast<std::chrono::minutes>(diff).count());
    case 'H':
    case 'h':
      return int(std::chrono::duration_cast<std::chrono::hours>(diff).count());
    default:
      break;
  }
  return 0;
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

std::vector<unsigned char> StringToUTF8(const std::string& str) {
  std::vector<unsigned char> utf8Bytes;
  for (char ch : str) {
    if (ch < 0x80) {
      utf8Bytes.push_back(ch);
    } else if (ch < 0x800) {
      utf8Bytes.push_back(0xC0 | (ch >> 6));
      utf8Bytes.push_back(0x80 | (ch & 0x3F));
    } else if (ch < 0x10000) {
      utf8Bytes.push_back(0xE0 | (ch >> 12));
      utf8Bytes.push_back(0x80 | ((ch >> 6) & 0x3F));
      utf8Bytes.push_back(0x80 | (ch & 0x3F));
    } else {
      utf8Bytes.push_back(0xF0 | (ch >> 18));
      utf8Bytes.push_back(0x80 | ((ch >> 12) & 0x3F));
      utf8Bytes.push_back(0x80 | ((ch >> 6) & 0x3F));
      utf8Bytes.push_back(0x80 | (ch & 0x3F));
    }
  }
  return utf8Bytes;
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
  for (size_t i = 0, n = str.size(); i < n; i++) {
    if (str[i] == '&') {  // 找到一个转义序列
      size_t j = i + 1;
      while (j < n && str[j] != ';') j++;  // 找到序列的结束位置
      if (j == n) {                        // 没有找到序列的结束位置
        result += str.substr(i);           // 将剩余的字符串添加到结果中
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

std::string RebuildXML(const std::string& str) {
  rapidxml::xml_document<> doc;
  try {
    auto reqCopy = str;
    doc.parse<0>(&reqCopy.front());
  } catch (...) {
    return str;
  }
  std::string result;
  rapidxml::print(std::back_inserter(result), doc, 0);
  return result;
}

bool IPInWhiteList(const std::string& targetIP, const std::vector<std::string>& whiteList) {
  if (whiteList.empty()) return true;
  return std::any_of(whiteList.begin(), whiteList.end(), [&](const std::string& matchIP) {
    if (matchIP == "0.0.0.0") return true;
    if (matchIP.find('/') != std::string::npos) {
      return IPInRange(targetIP, matchIP);
    }
    return targetIP == matchIP;
  });
}

bool IPInRange(const std::string& targetIP, const std::string& matchIPRange) {
  // 解析IP地址范围
  size_t pos = matchIPRange.find('/');
  std::string baseIP = matchIPRange.substr(0, pos);
  int range = std::stoi(matchIPRange.substr(pos + 1));

  // 拆分目标IP地址
  std::vector<int> ipParts;
  std::stringstream ss(targetIP);
  std::string ipPart;
  while (std::getline(ss, ipPart, '.')) {
    ipParts.push_back(std::stoi(ipPart));
  }

  // 拆分匹配IP地址
  std::vector<int> baseParts;
  std::stringstream baseSS(baseIP);
  std::string basePart;
  while (std::getline(baseSS, basePart, '.')) {
    baseParts.push_back(std::stoi(basePart));
  }

  // 计算IP地址范围
  int ip = (ipParts[0] << 24) | (ipParts[1] << 16) | (ipParts[2] << 8) | ipParts[3];
  int base = (baseParts[0] << 24) | (baseParts[1] << 16) | (baseParts[2] << 8) | baseParts[3];
  int mask = ~((1 << (32 - range)) - 1);

  return (ip & mask) == (base & mask);
}

std::string GetRequestIP(cinatra::request& req) {
  auto conn = req.get_conn<cinatra::NonSSL>();
  return conn->remote_ip_port().first;
}

rapidxml::xml_node<char>* GetDeepestNode(rapidxml::xml_node<char>* node) {
  while (node) {
    auto tempNode = node->first_node();
    if (!tempNode) break;
    node = node->last_node();
  }
  return node;
}

}  // namespace xboard
}  // namespace xbrother