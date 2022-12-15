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
  std::string deviceParent;    //设备上一级目录
  std::string local;           //位置（格式：deviceParent/deviceID）
  std::string resourceID;      //资源ID
  std::string parentID;        //父节点ID
  std::string seriesID;        //测点系列号系列（唯一）
  bool isDevice;               //是设备
  int deviceIndex;             //设备序号
};

class SpotManager : public IResourceObserver,
                    public std::enable_shared_from_this<SpotManager> {
 public:
  SpotManager();
  bool Init();
  bool ProactiveUpdate();
  std::string GetVualeType(const std::string& name);
  std::string getDeviceInfo() { return m_info; };
  bool GetSpotResource(const std::string& resourceID, SpotResource& spot);
  bool GetSpotByDevice(const std::string& deviceID,
                       std::vector<std::string>& spots);

 protected:
  void OnUpdate(const std::string& str) final;

 private:
  //从cmdb更新构建resource
  std::vector<SpotResource> BuildResource(const std::string& str);
  std::map<std::string, std::vector<std::string>> m_mapDeviceToSpot;
  std::map<std::string, SpotResource> m_mapSpotToDeviceInfo;
  std::string m_info;
};

}  // namespace xboard
}  // namespace xbrother
