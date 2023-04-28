#include "resource_context.h"

#include "common_table_define.h"
#include "rapidcsv.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

//解析点表，调用各个模块的解析方法
void ResourceContext::LoadFile(const std::string& path) {
  rapidcsv::Document doc(path);
  auto rowCount = doc.GetRowCount();
  std::string init = "";
  std::string& currThirdDid = init;
  std::string& currSpid = init;
  std::string& currRid = init;
  //通知各模块清理ID引用
  for (const auto& funcIt : m_name2clearFunc) {
    if (funcIt.second) funcIt.second();
  }
  for (size_t i = 1, n = doc.GetRowCount(); i < n; i++) {
    auto cellValues = doc.GetRow<std::string>(i);

    const std::string& thirdDid = cellValues[InitTableHeader::DeviceID];
    const std::string& spid = cellValues[InitTableHeader::SPID];
    const std::string& rid = cellValues[InitTableHeader::ResourceID];

    // ID不相同时再更新
    if (currThirdDid != thirdDid) {
      currThirdDid = string_util::GetOrAddSet<std::string>(m_thirdDids, thirdDid);
    }
    if (currSpid != spid) {
      currSpid = string_util::GetOrAddSet<std::string>(m_spids, spid);
    }
    if (currRid != rid) {
      currRid = string_util::GetOrAddSet<std::string>(m_resourceIDs, rid);
    }
    //通知各模块加载一条数据
    for (const auto& funcIt : m_name2loadFunc) {
      if (funcIt.second) funcIt.second(currThirdDid, currSpid, currRid, cellValues);
    }
  }
  //通知各模块解析结束
  for (const auto& funcIt : m_name2finishFunc) {
    if (funcIt.second) funcIt.second(rowCount);
  }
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