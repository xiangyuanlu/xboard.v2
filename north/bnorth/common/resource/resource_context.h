
/*
目的：
1避免每个模块重复读取一份全量表格
2自由解析和拓展数据结构
3所有ID共同使用一份ID的内存  ->使用string_view作为ID的类型
PS:去除表头(rapidcsv默认表头和数据分开，GetRowCount只记数据行数)，使用表头列号索引
由ResourceMgr管理，避免单例过多
*/

#pragma once

#include <functional>
#include <nlohmann/json.hpp>
#include <unordered_map>

#include "rapidcsv.h"
#include "resource_proxy.h"

namespace xbrother {
namespace xboard {

enum ContextNoticeType {
  All = (~0),
  Clear = (1 << 0),   //清空
  Parse = (1 << 1),   //解析
  Finish = (1 << 2),  //文件解析完成
};

struct StdConfigOption {
  std::string absoluteVal;
  std::string alarmLevel;
  std::string alarmThreshold;
  std::string endDelay;
  std::string optionID;
  std::string period;
  std::string relativeVal;
  std::string startDelay;
  std::string hysteresis;
};

//通知各模块清空ID相关缓存
using ClearCallback = std::function<void()>;

//一组即一个第三方设备下一些测点的数据,PS:包含了设备和测点的所有信息
using SpotDataGroup = DeviceProxy<std::vector<std::string>>;

//传入一组测点数据，若点表中严格按照设备排序，则该组测点为该设备的所有测点
using ParseCallback = std::function<void(const SpotDataGroup&)>;

//传入数据总行数，通知各模块已经加载结束
using FinishCallback = std::function<void(size_t)>;

class ResourceContext {
 public:
  bool LoadFile(const std::string& path, const std::unordered_map<std::string, int>& header2index);

  bool CheckFile(const std::string& path, const std::unordered_map<int, std::string>& sub2name, std::string& errorMsg);

  void Clear();

  void RegisterClearNotic(const std::string& name, ClearCallback callback);
  void RegisterParseNotic(const std::string& name, ParseCallback callback);
  void RegisterFinishNotice(const std::string& name, FinishCallback callback);

  void Degister(const std::string& name, int unusedType = ContextNoticeType::All);

  void SetRowData(const std::string& id, const StdConfigOption& data,
                  const std::unordered_map<std::string, int>& header2index);

  void Save2File();

  void BackupFile(const std::string& path);
  bool RecoverFile(const std::string& path);

 private:
  std::unordered_map<std::string, ClearCallback> m_name2clearFunc;
  std::unordered_map<std::string, ParseCallback> m_name2loadFunc;
  std::unordered_map<std::string, FinishCallback> m_name2finishFunc;
  rapidcsv::Document m_doc;
  std::string m_backupPath;  //备份文件路径
  std::unordered_map<std::string, int> m_spid2index;
};

}  // namespace xboard
}  // namespace xbrother