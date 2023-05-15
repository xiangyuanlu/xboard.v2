#include "resource_context.h"

#include "rapidcsv.h"
#include "resource_define.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

//解析点表，调用各个模块的解析方法
bool ResourceContext::LoadFile(const std::string& path, const std::unordered_map<std::string, int>& header2index) {
  auto thirdDidIndexIt = header2index.find(ResourceLabel::THIRD_DID);
  auto spidIndexIt = header2index.find(ResourceLabel::SPID);
  auto resourceIDIndexIt = header2index.find(ResourceLabel::RESOURCE_ID);
  if (thirdDidIndexIt == header2index.end() || spidIndexIt == header2index.end() ||
      resourceIDIndexIt == header2index.end())
    return false;

  auto thirdDidIndex = thirdDidIndexIt->second;
  auto spidIndex = spidIndexIt->second;
  auto resourceIDIndex = resourceIDIndexIt->second;

  rapidcsv::Document doc(path);
  auto rowCount = doc.GetRowCount();
  if (rowCount <= 0) return false;
  std::string init = "";
  std::string& currThirdDid = init;
  std::string& currSpid = init;
  std::string& currRid = init;
  //通知各模块清理ID引用
  for (const auto& funcIt : m_name2clearFunc) {
    if (funcIt.second) funcIt.second();
  }
  SpotDataGroup currSpotGroup;
  decltype(rowCount) currRow = 0;

  while (currRow < rowCount) {
    auto cellValues = doc.GetRow<std::string>(currRow);

    const std::string& thirdDid = cellValues[thirdDidIndex];
    const std::string& spid = cellValues[spidIndex];
    const std::string& rid = cellValues[resourceIDIndex];

    bool updateThirdDid = false;
    if (currThirdDid != thirdDid) {
      //当前读取到一条新设备数据，通知各模块加载上一个设备的一组测点数据
      if (!currThirdDid.empty()) {
        for (const auto& funcIt : m_name2loadFunc) {
          if (funcIt.second) funcIt.second(currSpotGroup);
        }
        //清空测点
        currSpotGroup.spotProxys.clear();
      }

      currThirdDid = bnorth_util::GetOrAddSet<std::string>(m_thirdDids, thirdDid);
      currSpotGroup.thirdDid = currThirdDid;
    }

    if (currSpid != spid) {
      currSpid = bnorth_util::GetOrAddSet<std::string>(m_spids, spid);
    }
    if (currRid != rid) {
      currRid = bnorth_util::GetOrAddSet<std::string>(m_resourceIDs, rid);
    }

    SpotProxy<std::vector<std::string>> spotRow(currSpid, currRid, cellValues);
    currSpotGroup.spotProxys.emplace(currSpid, spotRow);

    currRow++;
  }
  //通知各模块加载最后一组数据
  for (const auto& funcIt : m_name2loadFunc) {
    if (funcIt.second) funcIt.second(currSpotGroup);
  }
  //通知各模块解析结束
  for (const auto& funcIt : m_name2finishFunc) {
    if (funcIt.second) funcIt.second(rowCount);
  }
  return true;
}

void ResourceContext::RegisterClearNotic(const std::string& name, ClearCallback callback) {
  if (callback) m_name2clearFunc[name] = callback;
}

void ResourceContext::RegisterParseNotic(const std::string& name, ParseCallback callback) {
  if (callback) m_name2loadFunc[name] = callback;
}

void ResourceContext::RegisterFinishNotice(const std::string& name, FinishCallback callback) {
  if (callback) m_name2finishFunc[name] = callback;
}

void ResourceContext::Degister(const std::string& name, int unusedType) {
  if (unusedType & ContextNoticeType::Clear == ContextNoticeType::Clear) {
    m_name2clearFunc.erase(name);
  }
  if (unusedType & ContextNoticeType::Parse == ContextNoticeType::Parse) {
    m_name2loadFunc.erase(name);
  }
  if (unusedType & ContextNoticeType::Finish == ContextNoticeType::Finish) {
    m_name2finishFunc.erase(name);
  }
}

}  // namespace xboard
}  // namespace xbrother