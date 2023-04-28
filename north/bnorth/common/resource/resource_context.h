
/*
目的：
1避免每个模块重复读取一份全量表格
2自由解析和拓展数据结构
3所有ID共同使用一份ID的内存  ->使用string_view作为ID的类型
PS:去除表头(rapidcsv默认表头和数据分开，GetRowCount只记数据行数)，使用表头列号索引
*/

#pragma once

#include <functional>
#include <set>
#include <string>
#include <unordered_map>

namespace xbrother {
namespace xboard {

enum ContextNoticeType {
  Clear = (1 << 0),   //清空
  Parse = (1 << 1),   //解析
  Finish = (1 << 2),  //文件解析完成
  // All = Parse | Finish
};

//通知各模块清空ID相关缓存
using ClearCallback = std::function<void()>;

//传入相关Key(thirdDid,spid,resourceID)和一行数据，通知各模块加载数据
//会确保Key在ResourceContext中有着正常的生命周期
using ParseCallback =
    std::function<void(const std::string&, const std::string&, const std::string&, const std::vector<std::string>&)>;
//传入数据行数，通知各模块已经加载结束
using FinishCallback = std::function<void(size_t)>;

class ResourceContext {
 public:
  static ResourceContext& GetInstance() {
    static ResourceContext instance;
    return instance;
  }
  ~ResourceContext() = default;
  ResourceContext(const ResourceContext&) = delete;
  ResourceContext& operator=(const ResourceContext&) = delete;

 public:
  void LoadFile(const std::string& path);

  void RegisterClearNotic(const std::string& name, ClearCallback callback);

  void RegisterParseNotic(const std::string& name, ParseCallback callback);

  void RegisterFinishNotice(const std::string& name, FinishCallback callback);

  void Degister(const std::string& name, int unusedType = (ContextNoticeType::Parse | ContextNoticeType::Finish));

 private:
  ResourceContext() = default;

  std::unordered_map<std::string, ClearCallback> m_name2clearFunc;
  std::unordered_map<std::string, ParseCallback> m_name2loadFunc;
  std::unordered_map<std::string, FinishCallback> m_name2finishFunc;

  std::set<std::string> m_thirdDids;    //第三方设备ID
  std::set<std::string> m_spids;        //第三方测点ID
  std::set<std::string> m_resourceIDs;  //测点ID
};

}  // namespace xboard
}  // namespace xbrother