//管理RID、OID映射关系和Value
#pragma once
#include <queue>
#include <unordered_map>
#include <variant>

#include "pkg/boarddef/spot_value.h"
#include "shared_resource/shared_resource_manager.h"
#include "snmpdef/mib_resource.h"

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
  inline static MIbArguments GetMIbArguments() { return mibArguments; }
  MibManager();
  void Init();
  void Update(bool defaultRule);
  //处理Spotalue，来源于process,直接来源于SnmpCenter
  void ProcessSpotValue(std::shared_ptr<std::vector<SpotValue>> spotValues);
  // void Clear();

  std::string GetValue(const std::string& oid);
  std::string GetNextOID(const std::string& oid);

 protected:
  void OnUpdate(const std::string& str) final;

 private:
  //从cmdb更新构建resource
  std::vector<MibResource> BuildResource(const std::string& str);
  //保存resource到默认点表
  void SaveResource(std::vector<MibResource>& resource);
  //从cmdb解析resource得到R-O
  bool ParseResource(std::vector<MibResource>& resource);
  //从点表解析resource得到R-O
  bool ParseResource();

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
  static MIbArguments mibArguments;
  // int m_iOidCount;
  std::string ConvertIDStyle(std::string str, const char formatChar);
};

}  // namespace xboard
}  // namespace xbrother
