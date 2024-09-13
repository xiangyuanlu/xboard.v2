
/*
目的：
1避免每个模块重复读取一份全量表格
2自由解析和拓展数据结构
PS:去除表头(rapidcsv默认表头和数据分开，GetRowCount只记数据行数)，使用表头列号索引
由ResourceMgr管理
*/

#pragma once

#include <functional>
#include <nlohmann/json.hpp>

#include "ID_accessor.h"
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
  bool LoadFile(const std::string& path, std::shared_ptr<IDAccessor>& idAccessor);

  bool CheckFile(const std::string& path, const std::unordered_map<int, std::string>& sub2name, std::string& errorMsg);

  std::string GetFileEncodeType(const std::string& filePath);

  bool Convert2UTF8(const std::string& filePath, const std::string& encode);

  void Clear();

  void Release();

  void RegisterClearNotic(const std::string& name, ClearCallback callback);
  void RegisterParseNotic(const std::string& name, ParseCallback callback);
  void RegisterFinishNotice(const std::string& name, FinishCallback callback);
  void Degister(const std::string& name, int unusedType = ContextNoticeType::All);

  void SetRow(const std::string& thridDid, const std::string& spid, const std::vector<std::string>& rowValues,
              bool replace = true);

  //主动存储一次文件
  void SaveFile() { m_doc.Save(); }
  void BackupFile(const std::string& path);
  bool RecoverFile(const std::string& path);

 private:
  void PublishParseNotice(const SpotDataGroup& dataGroup);
  void PublishClearNotice();
  void PublishFinishNotice(size_t count);

  std::string CombineRowID(const std::string& thridDid, const std::string& spid) { return thridDid + " " + spid; }

 private:
  std::unordered_map<std::string, ClearCallback> m_name2clearFunc;
  std::unordered_map<std::string, ParseCallback> m_name2loadFunc;
  std::unordered_map<std::string, FinishCallback> m_name2finishFunc;
  rapidcsv::Document m_doc;
  std::string m_backupPath;                               //备份文件路径
  std::unordered_map<std::string, size_t> m_rowID2index;  // rowID使用ThridDid+' '+SPID
};

}  // namespace xboard
}  // namespace xbrother