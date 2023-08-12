#include "source_index.h"

#include "resource_define.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

bool SourceIndex::Load(const std::string& indexFilePath) {
  nlohmann::json headerIndex;
  if (!bnorth_util::ParseJsonFile(indexFilePath, headerIndex)) return false;
  for (auto& [key, subAndName] : headerIndex.items()) {
    indexs.emplace(key, std::atoi(std::string(subAndName[0]).c_str()));
    names.emplace(std::atoi(std::string(subAndName[0]).c_str()), std::string(subAndName[1]));
  }
  indexSize = indexs.size();
  return true;
}

}  // namespace xboard
}  // namespace xbrother