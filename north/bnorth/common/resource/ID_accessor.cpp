#include "ID_accessor.h"

#include "resource_define.h"

namespace xbrother {
namespace xboard {

bool StdIDAccessor::LoadIndex(const std::unordered_map<std::string, int> &header2index) {
  auto thirdDidIndexIt = header2index.find(ResourceLabel::THIRD_DID);
  auto spidIndexIt = header2index.find(ResourceLabel::SPID);
  auto resourceIDIndexIt = header2index.find(ResourceLabel::RESOURCE_ID);
  if (thirdDidIndexIt == header2index.end() || spidIndexIt == header2index.end() ||
      resourceIDIndexIt == header2index.end())
    return false;

  m_resourceIDIndex = resourceIDIndexIt->second;
  m_thirdDidIndex = thirdDidIndexIt->second;
  m_SPIDIndex = spidIndexIt->second;

  return true;
}

bool StdIDAccessor::LoadRow(const std::vector<std::string> &rowData) {
  m_resourceID = rowData[m_resourceIDIndex];
  m_thirdDid = rowData[m_thirdDidIndex];
  m_SPID = rowData[m_SPIDIndex];
  return true;
}

}  // namespace xboard
}  // namespace xbrother