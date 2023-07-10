// rapidcsv的空行会加载为包含一个空字符串的数组

#include "resource_context.h"

#include <malloc.h>
#include <unistd.h>

#include "pkg/util/log/log.h"
#include "resource_define.h"
#include "src/common_util.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

//解析点表，调用各个模块的解析方法
//每次解析,做一次备份
//如果解析失败,尝试恢复
bool ResourceContext::LoadFile(const std::string& path, const std::unordered_map<std::string, int>& header2index) {
  {
    auto thirdDidIndexIt = header2index.find(ResourceLabel::THIRD_DID);
    auto spidIndexIt = header2index.find(ResourceLabel::SPID);
    auto resourceIDIndexIt = header2index.find(ResourceLabel::RESOURCE_ID);
    if (thirdDidIndexIt == header2index.end() || spidIndexIt == header2index.end() ||
        resourceIDIndexIt == header2index.end())
      return false;

    auto thirdDidIndex = thirdDidIndexIt->second;
    auto spidIndex = spidIndexIt->second;
    auto resourceIDIndex = resourceIDIndexIt->second;

    m_doc.Load(path);
    auto rowCount = m_doc.GetRowCount();
    auto columnSize = m_doc.GetColumnNames().size();
    if (rowCount <= 0) return false;
    //通知各模块清理ID引用
    for (const auto& funcIt : m_name2clearFunc) {
      if (funcIt.second) funcIt.second();
    }
    decltype(rowCount) loadedCount = 0;
    SpotDataGroup currSpotGroup;
    for (decltype(rowCount) currRow = 0; currRow < rowCount; currRow++) {
      auto cellValues = m_doc.GetRow<std::string>(currRow);
      if (cellValues.size() != columnSize) continue;

      const std::string& thirdDid = cellValues[thirdDidIndex];
      const std::string& spid = cellValues[spidIndex];
      const std::string& rid = cellValues[resourceIDIndex];
      if (thirdDid.empty() || spid.empty() || rid.empty()) continue;

      if (currSpotGroup.thirdDid != thirdDid) {
        //当前读取到一条新设备数据，通知各模块加载上一个设备的一组测点数据
        if (!currSpotGroup.thirdDid.empty()) {
          for (const auto& funcIt : m_name2loadFunc) {
            if (funcIt.second) funcIt.second(currSpotGroup);
          }
          //清空测点
          currSpotGroup.spotProxys.clear();
        }
        currSpotGroup.thirdDid = thirdDid;
      }
      SpotProxy<std::vector<std::string>> spotRow(spid, rid, cellValues);
      currSpotGroup.spotProxys.emplace(spid, spotRow);
      m_spid2index[thirdDid + "-" + spid] = currRow;
      loadedCount++;
    }
    //通知各模块加载最后一组数据
    for (const auto& funcIt : m_name2loadFunc) {
      if (funcIt.second) funcIt.second(currSpotGroup);
    }
    //通知各模块解析结束
    for (const auto& funcIt : m_name2finishFunc) {
      if (funcIt.second) funcIt.second(loadedCount);
    }
    Info("bnorth: load {} spots from total {} row, csv file: {}", loadedCount, rowCount, path);
    BackupFile(path);
  }
  malloc_trim(0);
  return true;
}

/**
 * @brief 校验配置表,去除ID前后空格和空行
 * 表头必须是配置的表头，每行要么为空，要么rowsize与表头相同
 *
 * @param path 文件绝对路径
 * @param sub2name 表头索引
 * @param errorMsg 校验结果
 * @return bool
 */
bool ResourceContext::CheckFile(const std::string& path, const std::unordered_map<int, std::string>& sub2name,
                                std::string& errorMsg) {
  rapidcsv::Document tempDoc(path);
  auto colNames = tempDoc.GetColumnNames();
  int rowSize = colNames.size();
  //以配置的索引文件为准
  for (const auto& [sub, labelName] : sub2name) {
    if (sub >= rowSize || labelName != colNames[sub]) {
      errorMsg = "第" + std::to_string(sub + 1) + "列:" + colNames[sub] + " 应为:" + labelName;
      return false;
    }
  }
  for (size_t i = 0, n = tempDoc.GetRowCount(); i < n; ++i) {
    auto rowDatas = tempDoc.GetRow<std::string>(i);
    int currSize = rowDatas.size();
    if (currSize > 1 && currSize != rowSize) {
      errorMsg = "第" + std::to_string(i + 1) + "行数据异常";
      return false;
    }
    for (auto& rowData : rowDatas) {
      rowData = bnorth_util::Trim(rowData);
    }
    tempDoc.SetRow(i, rowDatas);
  }
  tempDoc.Save();
  return true;
}

//清理缓存和文件
void ResourceContext::Clear() {
  for (const auto& funcIt : m_name2clearFunc) {
    if (funcIt.second) funcIt.second();
  }
  m_doc.Clear();
}

void ResourceContext::SetRowData(const std::string& id, const StdConfigOption& data,
                                 const std::unordered_map<std::string, int>& header2index) {
  auto itAbs = header2index.find(RuleAttributeLabel::ABSOLUTEVAL);
  auto itLevel = header2index.find(RuleAttributeLabel::ALARM_LEVEL);
  auto itTheshold = header2index.find(RuleAttributeLabel::ALARM_THRESHOLD);
  auto itEnd = header2index.find(RuleAttributeLabel::END_DELAY);
  auto itHys = header2index.find(RuleAttributeLabel::HYSTERESIS);
  auto itOption = header2index.find(RuleAttributeLabel::OPTION_ID);
  auto itPeriod = header2index.find(RuleAttributeLabel::PERIOD);
  auto itRelativeval = header2index.find(RuleAttributeLabel::RELATIVEVAL);
  auto itStart = header2index.find(RuleAttributeLabel::START_DELAY);
  if (itAbs == header2index.end() || itLevel == header2index.end() || itTheshold == header2index.end() ||
      itEnd == header2index.end() || itHys == header2index.end() || itOption == header2index.end() ||
      itPeriod == header2index.end() || itRelativeval == header2index.end() || itStart == header2index.end()) {
    return;
  }

  auto it = m_spid2index.find(id);
  if (it != m_spid2index.end()) {
    auto row = it->second;
    auto cellValues = m_doc.GetRow<std::string>(row);
    cellValues[itAbs->second] = data.absoluteVal;
    cellValues[itLevel->second] = data.alarmLevel;
    cellValues[itTheshold->second] = data.alarmThreshold;
    cellValues[itEnd->second] = data.endDelay;
    cellValues[itHys->second] = data.hysteresis;
    cellValues[itOption->second] = data.optionID;
    cellValues[itPeriod->second] = data.period;
    cellValues[itRelativeval->second] = data.relativeVal;
    cellValues[itStart->second] = data.startDelay;

    m_doc.SetRow(row, cellValues);
  }
}

void ResourceContext::Save2File() { m_doc.Save(); }

//成功保存的文件,做一个备份
void ResourceContext::BackupFile(const std::string& path) {
  m_backupPath = path + ".backup";
  std::string cmd = "cp " + path + " " + m_backupPath;
  OpDebug("bnorth: execute backup file command: {}", cmd);
  system(cmd.c_str());
}

bool ResourceContext::RecoverFile(const std::string& path) {
  if (m_backupPath.empty() || access(m_backupPath.c_str(), F_OK) != F_OK) return false;
  std::string cmd = "mv " + m_backupPath + " " + path;
  m_backupPath.clear();
  Info("bnorth: execute recover file command: {}", cmd);
  if (system(cmd.c_str()) != 0) {
    Error("bnorth: executed recover buckup file command: {} failed", cmd);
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
  if ((unusedType & ContextNoticeType::Clear) == ContextNoticeType::Clear) {
    m_name2clearFunc.erase(name);
  }
  if ((unusedType & ContextNoticeType::Parse) == ContextNoticeType::Parse) {
    m_name2loadFunc.erase(name);
  }
  if ((unusedType & ContextNoticeType::Finish) == ContextNoticeType::Finish) {
    m_name2finishFunc.erase(name);
  }
}

}  // namespace xboard
}  // namespace xbrother