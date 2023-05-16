#include "common_util.h"

#include <unistd.h>

#include <fstream>

namespace xbrother {

namespace bnorth_util {

//目前ID为xxx_xxx_xxx，有可能改回xxx_xxx_xxx_xxx_xxx保险起见，使用起始两段
std::string_view GetParentID(const std::string& sourceID) {
  auto endPos = sourceID.find('_');
  if (endPos == std::string::npos) return sourceID;
  endPos++;
  endPos = sourceID.find('_', endPos);
  if (endPos == std::string::npos) return sourceID;
  return std::string_view(sourceID.c_str(), endPos);
}

std::string_view GetParentID(const std::string_view& sourceID) {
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

// template <typename T>
// T& GetOrAddSet(std::set<T>& targetSet, const T& targetData) {
//   auto it = targetSet.find(targetData);
//   if (it != targetSet.end()) {
//     return *it;
//   }
//   auto ret = targetSet.insert(targetData);
//   return *(ret.first);
// }

}  // namespace bnorth_util
}  // namespace xbrother