//管理RID、OID映射关系和Value
#pragma once
#include <queue>
#include <unordered_map>
// #include <variant>
#include "mib_resource.h"
#include "pkg/boarddef/spot_value.h"
#include "shared_resource/shared_resource_manager.h"

namespace xbrother {
namespace xboard {

// MibResource
// 设备名、设备编码、测点名，OID，值类型，测点ID，读写权限，单位，值列举，设备类型
class MibManager : public IResourceObserver {
 public:
  static std::shared_ptr<MibManager> GetInstance() {
    static std::shared_ptr<MibManager> instance =
        std::make_shared<MibManager>();
    return instance;
  }
  MibManager();
  void init();
  //处理Spotalue，来源于process,直接来源于SnmpCenter
  void processSpotValue(std::shared_ptr<std::vector<SpotValue>> spotValues);
  // void Clear();

  // std::variant<int64_t, double, std::string> GetValue(const std::string&
  // oid);
 protected:
  void onUpdate(const std::string& str) final;

 private:
  //从cmdb更新构建resource
  std::vector<MibResource> buildResource(const std::string& str);
  //保存resource到默认点表
  void saveResource(std::vector<MibResource>& resource);
  //从cmdb解析resource得到R-O
  bool parseResource(std::vector<MibResource>& resource);
  //从点表解析resource得到R-O
  bool parseResource();

  // rid-oid映射关系，其中rid为设备编码+测点ID
  std::unordered_map<std::string, std::string> m_ridOidSnap;
  // deviceName-index映射关系，用于确定某个设备的index
  std::unordered_map<std::string, int> deviceIndexMap;
  // oid-value快照用于查找spotvalue
  std::unordered_map<std::string, std::shared_ptr<SpotValue>> m_oidValueSnap;
  //使用默认R-O规则
  bool defaultOID;
  //控制更新m_ridOidSnap
  std::mutex m_mutex;
  // int m_iOidCount;
  std::string convertIDStyle(std::string str, const char formatChar);
};

}  // namespace xboard
}  // namespace xbrother
