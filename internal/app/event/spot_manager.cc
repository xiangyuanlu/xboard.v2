//已知缺陷：使用rapidjson，如果数据格式错误将直接导致断言失败崩溃
// TODO:考虑使用<nlohmann/json.hpp>库替换
#include "spot_manager.h"

#include <unistd.h>

#include <OpenXLSX.hpp>
#include <nlohmann/json.hpp>

#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {
// using internal::pkg::proto::common::ResourceIDs;

SpotManager::SpotManager() {}

// TODO:将初始化R-O-V分离
bool SpotManager::Init() {
  SharedResourceManager::GetInstance().Attach(shared_from_this());
  ProactiveUpdate();
  return true;
}

bool SpotManager::ProactiveUpdate(){
  SharedResourceManager::GetInstance().UpdateResource(false);
  return true;
}

// cmdb中resource有更新
void SpotManager::OnUpdate(const std::string& str) {
  m_info = str;
  auto resources = BuildResource(str);
  std::cout << "spot info:" << str << std::endl;
  Info("spot info:{}", str);
}

//从cmdb获取resource,格式/r/n{}/r/n{}，不生成OID，需要经过解析
std::vector<SpotResource> SpotManager::BuildResource(const std::string& str) {
  if (str.size() < 10) {
    Info("get empty resource from cmdb : is it really what you want?");
    return {};
  }
  // PS：返回的resource以RID排序，一个设备后面跟着他的测点
  std::size_t beg = 2;
  std::size_t end = 2;
  std::vector<SpotResource> resVector;
  while (beg >= end) {
    end = str.find_first_of("\r\n", beg);
    std::string token;
    if (end != std::string::npos) {
      token = str.substr(beg, end - beg);
      beg = end + 2;
    } else {
      //解析到最后一个resource，找不到下一个/r/n
      token = str.substr(beg);
    }
    try {
      SpotResource resource;
      nlohmann::json tokenJson;
      tokenJson = nlohmann::json::parse(token);
      // attributes字段是一个json的字符串(已知bug：采集器上有时会被解析成object)
      nlohmann::json attrJson;
      if (tokenJson["attributes"].is_string()) {
        std::string attr = tokenJson["attributes"];
        attrJson = nlohmann::json::parse(attr);
      } else {
        attrJson = tokenJson["attributes"];
      }
      if (attrJson["device_type"].empty()) {
        //是一个测点，从父节点查找设备信息,并且父节点设备一定在resVector尾部
        resource = resVector[resVector.size() - 1];
        resource.isDevice = false;
        // resource.resourceID = tokenJson["resource_id"];
        resource.parentID = tokenJson["parent_id"];
        resource.spotName = attrJson["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        resource.valueType = attrJson["value_type"];
        // resource.parentID = attrJson["parent_id"];
        resource.spotID = attrJson["map_ids"];
        resource.access = attrJson["access"];
        resource.unit = attrJson["unit"];
        resource.valueEnum = attrJson["mapper"];
        resource.seriesID = attrJson["id"];

        resource.resourceID = resource.parentID + "_" + resource.seriesID;
        resource.deviceID = resource.parentID;

        auto it = m_mapDeviceToSpot.find(resource.parentID);
        if (it != m_mapDeviceToSpot.end()) {
          // auto spots = it->second;
          it->second.emplace_back(resource.resourceID);
        } else {
          m_mapDeviceToSpot[resource.parentID] = {resource.resourceID};
        }
      } else {
        //是一个设备
        resource.isDevice = true;
        resource.resourceID = tokenJson["resource_id"];
        resource.parentID = tokenJson["parent_id"];
        resource.deviceName = resource.spotName = attrJson["name"];
        resource.deviceID = resource.resourceID;
        // resource.deviceID = tokenJson["device_id"];
        // resource.parentID = attrJson["parent_id"];
        resource.deviceType = attrJson["device_type"];
        std::string transfer = attrJson["transfer"];
        //提取需要的transfer参数(至多查找三次';')
        /*int pEnd, pLen;
        int pTagTime = 0;
        for (pEnd = 1, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
          if (transfer[pEnd] == ';') {
            pTagTime++;
            if (pTagTime > 2) break;
          }
        }
        resource.transferParams = transfer.substr(0, pEnd);*/
        resource.transferParams = transfer;
        //参数解析
        std::string strSrc = resource.transferParams;
        std::string strPort;
        if (strSrc.find("ip") != strSrc.npos) {
          std::string strTemp =
              strSrc.substr(strSrc.find("ip=") + sizeof("ip=") - 1);
          std::string strTransfer = strTemp.substr(0, strTemp.find(";"));
          resource.deviceParent = strTransfer;

        } else if (strSrc.find("com") != strSrc.npos) {
          std::string strTemp =
              strSrc.substr(strSrc.find("com=") + sizeof("com=") - 1);
          std::string strTransfer = strTemp.substr(0, strTemp.find(";"));
          std::string strComDes = "COM";
          if (!strTransfer.empty()) {
            auto strNum = strTransfer.back();
            strComDes.push_back(strNum);
          }
          resource.deviceParent = strComDes;
        }
        if (strSrc.find("port") != strSrc.npos) {
          std::string strTemp =
              strSrc.substr(strSrc.find("port=") + sizeof("port=") - 1);
          strPort = strTemp.substr(0, strTemp.find(";"));
        }

        std::string strIPAndPort = resource.deviceParent + (strPort.empty() ? "" : std::string("_") + strPort);
        resource.local = strIPAndPort + "/" + resource.resourceID + ":" + resource.deviceName;
        auto it = m_mapDeviceToSpot.find(resource.resourceID);
        if (!resource.resourceID.empty() && it == m_mapDeviceToSpot.end()) {
          m_mapDeviceToSpot[resource.resourceID] = {};
        }
      }
      resVector.emplace_back(resource);
      if (!resource.resourceID.empty())
        m_mapSpotToDeviceInfo[resource.resourceID] = resource;
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    };
  }
  return resVector;
}

std::string SpotManager::GetVualeType(const std::string& name) {
  auto it = m_mapSpotToDeviceInfo.find(name);
  if (it != m_mapSpotToDeviceInfo.end()) {
    return it->second.valueType;
  }
  return "";
}

bool SpotManager::GetSpotResource(const std::string& resourceID,
                                  SpotResource& spot) {
  auto it = m_mapSpotToDeviceInfo.find(resourceID);
  if (it != m_mapSpotToDeviceInfo.end()) {
    spot = it->second;
    return true;
  }
  return false;
}

bool SpotManager::GetSpotByDevice(const std::string& deviceID,
                                  std::vector<std::string>& spots) {
  auto it = m_mapDeviceToSpot.find(deviceID);
  if (it != m_mapDeviceToSpot.end()) {
    spots = it->second;
    return true;
  }
  return false;
}

}  // namespace xboard
}  // namespace xbrother