#include "north_util.h"

using namespace internal::pkg::proto::north;

namespace xbrother {
namespace xboard {
NorthUtil::NorthUtil(/* args */) {}

NorthUtil::~NorthUtil() {}

std::vector<std::string> NorthUtil::EncodeByProtobufVec(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  std::vector<std::string> alldata;

  ValpkgBundle vb;
  int num = 0;
  for (auto& m : spotValue) {
    auto vp = vb.add_valpkgs();
    vp->set_resource_id(m.resource_id.c_str());
    vp->set_timestamp(m.timestamp);
    vp->set_status(m.status);
    vp->set_value(m.value.c_str());
    num++;
    if (num > 1000) {
      auto size = vb.ByteSizeLong();
      if (size >= sizeof(buffer)) {
        Error("[%s] mqtt message to big :{%s} bytes", size);
        alldata.clear();
        return alldata;
      } else {
        vb.SerializeToArray(buffer, size);
        std::string part(buffer, size);
        alldata.emplace_back(part);
      }
      vb.clear_valpkgs();
      num = 0;
    }
  }

  auto size = vb.ByteSizeLong();
  if (size >= sizeof(buffer)) {
    Error("[%s] mqtt message to big :{%s} bytes", size);
    alldata.clear();
    return alldata;
  } else {
    vb.SerializeToArray(buffer, size);
    std::string part(buffer, size);
    alldata.emplace_back(part);
  }
  return std::move(alldata);
}

std::string NorthUtil::EncodeByProtobuf(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  ValpkgBundle vb;
  int num = 0;
  for (auto& m : spotValue) {
    auto vp = vb.add_valpkgs();
    vp->set_resource_id(m.resource_id.c_str());
    vp->set_timestamp(m.timestamp);
    vp->set_status(m.status);
    vp->set_value(m.value.c_str());
  }
  //return std::move(vb.SerializeAsString());
  return "";
}

std::string NorthUtil::EncodeResourceByProtobuf() {
  std::string attributes1 = "";
  std::string attributes2 = "";
  {
    rapidjson::Document doc;
    doc.SetObject();
    rapidjson::Document::AllocatorType& allocator = doc.GetAllocator();
    doc.AddMember("ci_type", "2", allocator);
    doc.AddMember("name", "共济温湿度TH03—test", allocator);
    doc.AddMember("resource_id", "11_0_3", allocator);
    doc.AddMember("deleted", 0, allocator);
    doc.AddMember("device_info", "2.5.14", allocator);
    doc.AddMember("device_type", "2.5.14.1.1.1.2", allocator);
    doc.AddMember("is_collect", 0, allocator);
    doc.AddMember("limit_interval", 1000, allocator);
    doc.AddMember("org_pid", "11", allocator);
    doc.AddMember("parent_id", "project_root", allocator);
    doc.AddMember("protocol", "protocol=modbusRTU;addr=1", allocator);
    doc.AddMember("read_spot_cnt", 1, allocator);
    doc.AddMember("status_rule", "status_rule=1;param=5", allocator);
    doc.AddMember("transfer", "transfer=TcpTransfer;ip=192.168.4.133;port=21001;timeout=5000", allocator);
    doc.AddMember("vendor_info", "1.1.1.2", allocator);
    rapidjson::StringBuffer sb;
    rapidjson::Writer<rapidjson::StringBuffer> writer(sb);
    doc.Accept(writer);
    attributes1 = sb.GetString();
  }
  {
    rapidjson::Document doc;
    doc.SetObject();
    rapidjson::Document::AllocatorType& allocator = doc.GetAllocator();
    doc.AddMember("ci_type", "3", allocator);
    doc.AddMember("name", "湿度", allocator);
    doc.AddMember("resource_id", "11_0_3_1_2_0", allocator);
    doc.AddMember("map_ids", "1_2_0", allocator);
    doc.AddMember("access", "rw", allocator);
    doc.AddMember("compressor", "compressor=DefCompressor;type=value;param=0.5;interval=60", allocator);
    doc.AddMember("data_source", 0, allocator);
    doc.AddMember("filter", "filter=DefFilter;max=9999999;min=-9999999;times=2", allocator);
    doc.AddMember("precision", "2", allocator);
    doc.AddMember("parent_id", "11_0_3", allocator);
    doc.AddMember("spot_type", "1", allocator);
    doc.AddMember("value_type", "float", allocator);
    doc.AddMember("org_pid", "11_0_3", allocator);
    rapidjson::StringBuffer sb;
    rapidjson::Writer<rapidjson::StringBuffer> writer(sb);
    doc.Accept(writer);
    attributes2 = sb.GetString();
  }

  //std::cout << "attributes1:" << attributes1 << std::endl;
  //std::cout << "attributes2:" << attributes1 << std::endl;

  ResourceBundle rb;
  auto r1 = rb.add_resources();
  r1->set_resource_id("11_0_3");
  r1->set_parent_id("project_root");
  r1->set_attributes(attributes1);  // attributes1 是json
  r1->set_version(28427);

  auto r2 = rb.add_resources();
  r2->set_resource_id("11_0_3_1_2_0");
  r2->set_parent_id("11_0_3");
  r2->set_attributes(attributes2);
  r2->set_version(28427);
  // rb.SerializeToArray(buffer, rb.ByteSizeLong());
  std::string tmp = rb.SerializeAsString();
  //std::cout << "rb:" << rb.DebugString() << std::endl;
  // std::string part(buffer, rb.ByteSizeLong());
  return tmp;
}

/* std::string NorthUtil::GetIP(const std::string& network_name) {
  // int ret = xbrother::util::Exec::Run("ip r s | grep default").find("bond") != string::npos ? 1 : 0;
  // std::cout<<"ret:"<<ret<<std::endl;
  std::string ipJson = xbrother::util::Exec::Run("ip -j addr");
  rapidjson::Document doc;
  doc.Parse(ipJson.c_str());
  if (doc.IsArray()) {
    for (rapidjson::SizeType i = 0; i < doc.Size(); i++) {
      if (doc[i].IsObject()) {
        if (!doc[i].HasMember("ifname")) {
          continue;
        }

        std::string name = doc[i]["ifname"].GetString();
        if (name.compare(network_name) != 0) {
          continue;
        }

        if (!doc[i].HasMember("addr_info") || !doc[i]["addr_info"].IsArray() || doc[i]["addr_info"].Size() == 0) {
          continue;
        }

        return doc[i]["addr_info"][0]["local"].GetString();
      }
    }
  }
}
 */
std::string NorthUtil::EncodeByRapidJson(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  try {
    rapidjson::Document doc;
    doc.SetObject();
    rapidjson::Document::AllocatorType& allocator = doc.GetAllocator();

    rapidjson::Value resource_id(rapidjson::kStringType);
    resource_id.SetString(boardInfo.resource_id.c_str(), boardInfo.resource_id.size());

    rapidjson::Value real_value(rapidjson::kStringType);
    real_value.SetString(boardInfo.value.c_str(), boardInfo.value.size());

    doc.AddMember("resource_id", resource_id, allocator);
    doc.AddMember("timestamp", boardInfo.timestamp, allocator);
    doc.AddMember("status", boardInfo.status, allocator);
    doc.AddMember("real_value", real_value, allocator);

    rapidjson::Value objectArray(rapidjson::kArrayType);
    for (unsigned int j = 0; j < spotValue.size(); j++) {
      rapidjson::Value obj(rapidjson::kObjectType);

      rapidjson::Value resource_id_spot(rapidjson::kStringType);
      resource_id_spot.SetString(spotValue[j].resource_id.c_str(), spotValue[j].resource_id.size());

      rapidjson::Value real_value_spot(rapidjson::kStringType);
      real_value_spot.SetString(spotValue[j].value.c_str(), spotValue[j].value.size());

      obj.AddMember("resource_id", resource_id_spot, allocator);
      obj.AddMember("timestamp", spotValue[j].timestamp, allocator);
      obj.AddMember("status", spotValue[j].status, allocator);
      obj.AddMember("real_value", real_value_spot, allocator);

      objectArray.PushBack(obj, allocator);
    }
    doc.AddMember("spots", objectArray, allocator);

    rapidjson::StringBuffer sb;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
    doc.Accept(writer);
    std::string jsonString = sb.GetString();

    return std::move(jsonString);

  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return "";
  }
}

std::vector<std::string> NorthUtil::EncodeByRapidJsonVec(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  std::vector<std::string> alldata;
  //待实现
  return alldata;
}


}  // namespace xboard
}  // namespace xbrother
