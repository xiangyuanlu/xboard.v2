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

SoptManager::SoptManager() {}

// TODO:将初始化R-O-V分离
bool SoptManager::Init() {
  SharedResourceManager::GetInstance().Attach(shared_from_this());
  SharedResourceManager::GetInstance().UpdateResource(false);
  return true;
}

// cmdb中resource有更新
void SoptManager::OnUpdate(const std::string& str) {
  auto resources = BuildResource(str);
  std::cout << "OnUpdate:" << str << std::endl;
}

//从cmdb获取resource,格式/r/n{}/r/n{}，不生成OID，需要经过解析
std::vector<SpotResource> SoptManager::BuildResource(const std::string& str) {
  /*if (str.size() < 10) {
    Error("parse resource from cmdb error: is empty!");
    return {};
  }
  m_mapSpotVauleType.clear();
  // PS：返回的resource以RID排序，一个设备后面跟着他的测点
  std::size_t beg = 2;
  std::size_t end = 2;
  std::vector<SpotResource> resVector;
  while (true) {
    end = str.find_first_of("\r\n", beg);
    std::string token;
    if (end != std::string::npos) {
      token = str.substr(beg, end - beg);
      beg = end + 2;
    } else {
      //解析到最后一个resource，找不到下一个/r/n
      token = str.substr(beg);
    }

    //解析token，即一个resource的json
    try {
      SpotResource resource;
      rapidjson::Document tokenJson;
      tokenJson.Parse(token.c_str());
      // parentID = tokenJson["parent_id"].GetString();
      // attributes字段是一个json的字符串
      rapidjson::Document attrJson;
      attrJson.Parse(tokenJson["attributes"].GetString());
      if (attrJson.HasMember("device_type")) {
        //是一个设备,默认是测点
        resource.isDevice = true;
        resource.resourceID = tokenJson["resource_id"].GetString();
        resource.deviceName = resource.spotName = attrJson["name"].GetString();
        // resource.deviceID = tokenJson["device_id"].GetString();
        resource.deviceType = attrJson["device_type"].GetString();
        // TODO过滤不需要的通信参数
        resource.transferParams = attrJson["transfer"].GetString();

      } else {
        //否则是一个测点，从父节点查找设备信息,并且父节点设备一定在尾部
        resource = resVector[resVector.size() - 1];
        resource.isDevice = false;
        resource.resourceID = tokenJson["resource_id"].GetString();
        resource.spotName = attrJson["name"].GetString();
        //只有int系列类型被视为INTEGER，其余为DisplayString
        resource.valueType = attrJson["value_type"].GetString();
        resource.spotID = attrJson["map_ids"].GetString();
        resource.access = attrJson["access"].GetString();
        resource._unit = attrJson["unit"].GetString();
        resource.valueEnum = attrJson["mapper"].GetString();
        m_mapSpotVauleType[resource.resourceID] = resource.valueType;
      }
      resVector.emplace_back(resource);
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    };

    if (beg < end) break;
  }
  return resVector;*/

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
        resource.resourceID = tokenJson["resource_id"];
        resource.spotName = attrJson["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        resource.valueType = attrJson["value_type"];
        ;
        resource.spotID = attrJson["map_ids"];
        resource.access = attrJson["access"];
        resource._unit = attrJson["unit"];
        resource.valueEnum = attrJson["mapper"];
      } else {
        //是一个设备
        resource.isDevice = true;
        resource.resourceID = tokenJson["resource_id"];
        resource.deviceName = resource.spotName = attrJson["name"];
        // resource.deviceID = tokenJson["device_id"];
        resource.deviceType = attrJson["device_type"];
        std::string transfer = attrJson["transfer"];
        //提取需要的transfer参数(至多查找三次';')
        int pEnd, pLen;
        int pTagTime = 0;
        for (pEnd = 1, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
          if (transfer[pEnd] == ';') {
            pTagTime++;
            if (pTagTime > 2) break;
          }
        }
        resource.transferParams = transfer.substr(0, pEnd);
      }
      resVector.emplace_back(resource);
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    };
  }
  return resVector;
}

std::string SoptManager::GetVualeType(const std::string& name) {
  auto it = m_mapSpotVauleType.find(name);
  if (it != m_mapSpotVauleType.end()) {
    return it->second;
  }
  return "";
}

}  // namespace xboard
}  // namespace xbrother