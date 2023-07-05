#include "common_util.h"

#include <unistd.h>

#include <fstream>
#include <iostream>
#include <sstream>

namespace xbrother {

namespace bnorth_util {

//目前ID为xxx_xxx_xxx，有可能改回xxx_xxx_xxx_xxx_xxx保险起见，使用起始两段
std::string GetParentID(const std::string& sourceID) {
  auto endPos = sourceID.find('_');
  if (endPos == std::string::npos) return sourceID;
  endPos++;
  endPos = sourceID.find('_', endPos);
  if (endPos == std::string::npos) return sourceID;
  return sourceID.substr(0, endPos);
}

bool ParseJsonFile(const std::string& filePath, nlohmann::json& result) {
  if (access(filePath.c_str(), F_OK) == 0) {
    std::ifstream ifStream(filePath);
    try {
      result = nlohmann::json::parse(ifStream);
    } catch (const std::exception& e) {
      return false;
    }
    ifStream.close();
    return true;
  }
  return false;
}

bool ParseJsonFile(const std::string& filePath, std::string& result) {
  std::ifstream fileStream(filePath);
  if (!fileStream) {
    return false;
  }
  std::stringstream buffer;
  buffer << fileStream.rdbuf();
  fileStream.close();
  result = buffer.str();
  return true;
}

bool SaveJsonFile(const std::string& filePath, const std::string& content) {
  std::ofstream file(filePath);
  if (!file.is_open()) return false;
  file << content;
  file.close();
  return true;
}

std::string Trim(const std::string& str) {
  std::size_t first = 0;
  std::size_t last = str.size() - 1;
  while (first <= last && str[first] == ' ') ++first;
  while (last >= first && str[last] == ' ') --last;
  return str.substr(first, last - first + 1);
}

std::string TrimLeftZero(const std::string& str) {
  auto nonZeroIndex = std::find_if(str.begin(), str.end(), [](char c) { return c != '0'; });
  return (nonZeroIndex != str.end()) ? std::string(nonZeroIndex, str.end()) : "0";
}

std::string PaddingLeftZeros(const std::string& str, std::size_t formatSize) {
  if (str.empty() || str.length() >= formatSize) return str;
  std::string paddedStr = str;
  paddedStr.insert(paddedStr.begin(), formatSize - str.length(), '0');
  return paddedStr;
}

//获取TF卡名称
std::string GetTFCard() {
  FILE* pp = popen("cat /proc/mounts | grep \"/media/mmcblk\"", "r");
  if (!pp) return "";
  char tmp[1024];
  if (fgets(tmp, sizeof(tmp), pp) == NULL) {
    pclose(pp);
    return "";
  }
  pclose(pp);
  return std::string(tmp);
}

}  // namespace bnorth_util
}  // namespace xbrother