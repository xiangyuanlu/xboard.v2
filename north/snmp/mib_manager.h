//管理RID-OID~Value映射关系
#pragma once
#include <nlohmann/json.hpp>
#include <queue>
#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "internal/pkg/proto/common/common.pb.h"
#include "msg_manager.h"
#include "shared_resource/shared_resource_manager.h"
#include "snmpdef/mib_define.h"
#include "snmpdef/snmp_conf.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::ProgressMsg;

class MibManager : public IResourceObserver {
 public:
  MibManager();
  ~MibManager();
  static std::shared_ptr<MibManager> GetInstance() {
    static std::shared_ptr<MibManager> instance =
        std::make_shared<MibManager>();
    return instance;
  }
  /************************************************管理******************/
  //初始化，观察资源
  bool Init(SnmpTableConf paths, ArgumentsConf arguments,
            std::string systemOID);
  //是否需要全量更新
  bool NeedUpdate(bool defaultRule);
  bool UpdateOption(bool defaultRule, std::string systemName);
  //主动更新资源，不等待返回
  bool Update(std::string flag = "snmp_north");

  void WaitResource();
  //释放R-O-V
  void FreeResource();
  /*************************************************资源******************/
  //自定义点表临时路径
  inline std::string GetImportFilePath() { return tablePaths.tempTablePath; }
  //导出资源点表路径
  bool GetExportFilePath(const std::string& params, std::string& result);
  //校验自定义点表并更新
  bool CheckFileAndLoad(std::string& result);

  void OnPostResource(const std::string& str);
  void OnDeviceDeleted(const std::string& rid);

  /**************************************************值******************/
  //处理Spotalue，来源于process,直接来源于SnmpCenter
  void ProcessSpotValue(std::shared_ptr<std::vector<SpotValue>> spotValues);

  bool Empty();
  bool ExistOID(const std::string& oid);
  std::string GetWriteRID(const std::string& oid);
  std::string GetNextOID(const std::string& oid);
  //获取oid对应的value,需要在调用处保证存在oid
  std::variant<int, std::string> GetValue(const std::string& oid);

  inline const ArgumentsConf& GetMIbArguments() { return mibArguments; }

 protected:
  void OnUpdate(const std::string& str, const std::string& flag) final;

 private:
  //设备的动态映射表,默认oid规则使用
  nlohmann::json GetMapper();
  void SaveMapper(const nlohmann::json& mapper);

  bool GetResource(const std::string& str, nlohmann::json& resJson);
  void SaveResource(const std::vector<MibResource>& resources);
  //从cmdb更新构建resource,供导出
  std::vector<MibResource> BuildResource(const nlohmann::json& resJson);
  //默认解析R-O-V
  bool ParseResource(const nlohmann::json& resJson);
  //自定义解析R-O-V
  bool ParseResource(const nlohmann::json& resJson,
                     std::unordered_map<std::pair<std::string, std::string>,
                                        std::string, hash_pair>& mapper);
  std::vector<std::string> GetRIDFromResource(const nlohmann::json& resJson);
  void ResetResource();

  // rid-oid映射关系，用于更新值
  std::unordered_map<std::string, std::string> m_ridOid;
  // oid-value快照,只写value设置为unknownErrorValue
  std::unordered_map<std::string, MibValue> m_oidValueSnap;
  //使用默认R-O规则
  bool defaultOID;

  std::shared_mutex m_mtxResource;            //读写R-O-V互斥量
  std::mutex m_mtxDefaultFile, m_mtxDIYFile;  //映射表文件互斥量
  std::mutex m_mtxNoEmptyResource;            // R-O-V非空互斥量
  std::condition_variable m_noEmptyResource;  // R-O-V非空条件变量
  std::thread fileThread;                     //写文件线程

  SnmpTableConf tablePaths;
  ArgumentsConf mibArguments;
  //静态资源麻烦，先暂时用pair，有其他需要保存的再改成map
  std::pair<std::string, std::string> systemResource;
};

}  // namespace xboard
}  // namespace xbrother
