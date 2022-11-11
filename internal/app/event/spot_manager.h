//管理RID-OID~Value映射关系
#pragma once
#include <map>
#include <string>
#include <vector>

#include "internal/app/event/shared_resource_manager.h"
namespace xbrother {
namespace xboard {

struct SpotResource {
  std::string deviceID;        //设备id
  std::string deviceName;      //设备名
  std::string spotID;          //测点ID
  std::string spotName;        //测点名称
  std::string valueType;       //值类型
  std::string access;          //读写权限
  std::string unit;            //单位
  std::string valueEnum;       //值列举
  std::string deviceType;      //设备类型
  std::string transferParams;  //通信参数
                               //****以下不保存在点表中
  std::string resourceID;      //资源ID
  bool isDevice;               //是设备
  int deviceIndex;             //设备序号
};

class SoptManager : public IResourceObserver,
                    public std::enable_shared_from_this<SoptManager> {
 public:
  SoptManager();
  bool Init();
  std::string GetVualeType(const std::string& name);
  std::string getDeviceInfo() { return m_info; };

 protected:
  void OnUpdate(const std::string& str) final;

 private:
  //从cmdb更新构建resource
  std::vector<SpotResource> BuildResource(const std::string& str);
  std::map<std::string, std::string> m_mapSpotVauleType;
  std::string m_info;
};

}  // namespace xboard
}  // namespace xbrother
