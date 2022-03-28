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
  auto header = vb.add_valpkgs();
  header->set_resource_id(boardInfo.resource_id.c_str());
  header->set_timestamp(boardInfo.timestamp);
  header->set_status(boardInfo.status);
  header->set_value(boardInfo.value.c_str());

  for (auto& m : spotValue) {
    auto body = vb.add_valpkgs();
    body->set_resource_id(m.resource_id.c_str());
    body->set_timestamp(m.timestamp);
    body->set_status(m.status);
    body->set_value(m.value.c_str());
  }
  return std::move(vb.SerializeAsString());
}

std::string NorthUtil::EncodeByProtobuf(std::shared_ptr<SpotValue> boardInfo, std::shared_ptr<std::vector<SpotValue>> spotValue) {
  ValpkgBundle vb;
  auto header = vb.add_valpkgs();
  header->set_resource_id(boardInfo->resource_id.c_str());
  header->set_timestamp(boardInfo->timestamp);
  header->set_status(boardInfo->status);
  header->set_value(boardInfo->value.c_str());

  for (auto& m : (*spotValue)) {
    auto body = vb.add_valpkgs();
    body->set_resource_id(m.resource_id.c_str());
    body->set_timestamp(m.timestamp);
    body->set_status(m.status);
    body->set_value(m.value.c_str());
  }

  // boardInfo.reset();
  // spotValue.reset();
  // Debug("{} protobuf data:%s", __FUNCTION__, vb.DebugString());
  // std::cout << "EncodeByProtobuf:" << vb.DebugString() << std::endl;
  return vb.SerializeAsString();
}

std::string NorthUtil::EncodeByProtobuf(SpotValue* boardInfo, std::vector<SpotValue>* spotValue) {
  ValpkgBundle vb;
  auto header = vb.add_valpkgs();
  header->set_resource_id(boardInfo->resource_id.c_str());
  header->set_timestamp(boardInfo->timestamp);
  header->set_status(boardInfo->status);
  header->set_value(boardInfo->value.c_str());

  for (auto& m : (*spotValue)) {
    auto body = vb.add_valpkgs();
    body->set_resource_id(m.resource_id.c_str());
    body->set_timestamp(m.timestamp);
    body->set_status(m.status);
    body->set_value(m.value.c_str());
  }
  return vb.SerializeAsString();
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

  // std::cout << "attributes1:" << attributes1 << std::endl;
  // std::cout << "attributes2:" << attributes1 << std::endl;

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
  // std::cout << "rb:" << rb.DebugString() << std::endl;
  // std::string part(buffer, rb.ByteSizeLong());
  return tmp;
}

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

    return jsonString;

  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return "";
  }
}

std::string NorthUtil::EncodeByRapidJson(std::shared_ptr<SpotValue> boardInfo, std::shared_ptr<std::vector<SpotValue>> spotValue) {
  try {
    rapidjson::Document doc;
    doc.SetObject();
    rapidjson::Document::AllocatorType& allocator = doc.GetAllocator();

    rapidjson::Value resource_id(rapidjson::kStringType);
    resource_id.SetString(boardInfo->resource_id.c_str(), boardInfo->resource_id.size());

    rapidjson::Value real_value(rapidjson::kStringType);
    real_value.SetString(boardInfo->value.c_str(), boardInfo->value.size());

    doc.AddMember("resource_id", resource_id, allocator);
    doc.AddMember("timestamp", boardInfo->timestamp, allocator);
    doc.AddMember("status", boardInfo->status, allocator);
    doc.AddMember("real_value", real_value, allocator);

    rapidjson::Value objectArray(rapidjson::kArrayType);

    for (auto& m : (*spotValue)) {
      rapidjson::Value obj(rapidjson::kObjectType);

      rapidjson::Value resource_id_spot(rapidjson::kStringType);
      resource_id_spot.SetString(m.resource_id.c_str(), m.resource_id.size());

      rapidjson::Value real_value_spot(rapidjson::kStringType);
      real_value_spot.SetString(m.value.c_str(), m.value.size());

      obj.AddMember("resource_id", resource_id_spot, allocator);
      obj.AddMember("timestamp", m.timestamp, allocator);
      obj.AddMember("status", m.status, allocator);
      obj.AddMember("real_value", real_value_spot, allocator);

      objectArray.PushBack(obj, allocator);
    }
    doc.AddMember("spots", objectArray, allocator);

    rapidjson::StringBuffer sb;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
    doc.Accept(writer);
    std::string jsonString = sb.GetString();

    return jsonString;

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

bool NorthUtil::CheckTF() {
  FILE* pp = popen("cat /proc/mounts | grep \"/dev/mmcblk0p1\"", "r");
  if (!pp) {
    Errorf("SetOption openFile Failed");
    std::cout << "SetOption openFile Failed" << std::endl;
    return false;
  } else {
    char tmp[1024];
    if (fgets(tmp, sizeof(tmp), pp) != NULL) {
      Infof("TF Card:%s", tmp);
      std::cout << "TF Card:" << tmp << std::endl;
    } else {
      Errorf("None TF Card ");
      std::cout << "None TF Card" << std::endl;
      return false;
    }
  }
  return true;
}

int64_t NorthUtil::GetCurTime_ms() {
  timeval tv;
  gettimeofday(&tv, 0);
  return (int64_t)tv.tv_sec * 1000 + (int64_t)tv.tv_usec / 1000;
}

int connect_timeout(int sockfd, struct sockaddr* serv_addr, int addrlen, int timeout_ms) {
  int flags = fcntl(sockfd, F_GETFL, 0);
  fcntl(sockfd, F_SETFL, flags | O_NONBLOCK);

  int n = connect(sockfd, serv_addr, sizeof(*serv_addr));
  if (n < 0) {
    /*
    EINPROGRESS表示connect正在尝试连接
    #define EWOULDBLOCK EAGAIN Operation would block
    */
    if (errno != EINPROGRESS && errno != EWOULDBLOCK) return -1;

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms - tv.tv_sec * 1000) * 1000;
    fd_set wset;
    FD_ZERO(&wset);
    FD_SET(sockfd, &wset);
    n = select(sockfd + 1, NULL, &wset, NULL, &tv);
    if (n < 0) {
      std::cout << "---------------------select error---------------" << std::endl;
      return -1;
    } else if (0 == n) {
      // 超时
      std::cout << "---------------------timeout---------------" << std::endl;
      return 0;
    }
  }
  fcntl(sockfd, F_SETFL, flags & ~O_NONBLOCK);  // 恢复为阻塞模式
  return 1;
}

std::string NorthUtil::getLocalIp() {
  std::string sLocalIp;
  struct ifaddrs* ifAddrStruct = NULL;
  void* tmpAddrPtr = NULL;

  getifaddrs(&ifAddrStruct);
  struct ifaddrs* ifAddr = ifAddrStruct;
  while (ifAddrStruct != NULL) {
    if (ifAddrStruct->ifa_addr->sa_family == AF_INET) {  // check it is IP4
      // is a valid IP4 Address
      tmpAddrPtr = &((struct sockaddr_in*)ifAddrStruct->ifa_addr)->sin_addr;
      char addressBuffer[INET_ADDRSTRLEN];
      inet_ntop(AF_INET, tmpAddrPtr, addressBuffer, INET_ADDRSTRLEN);
      std::string sIfName = ifAddrStruct->ifa_name;
      // Infof("%s sIfName: %s", __FUNCTION__, sIfName.c_str());
      if (sIfName == "eth0" || sIfName == "bond0") {
        sLocalIp = addressBuffer;
      }
      // Debugf("%s IP Address %s \n", ifAddrStruct->ifa_name, addressBuffer);
    } else if (ifAddrStruct->ifa_addr->sa_family == AF_INET6) {  // check it is IP6
      // is a valid IP6 Address
      tmpAddrPtr = &((struct sockaddr_in*)ifAddrStruct->ifa_addr)->sin_addr;
      char addressBuffer[INET6_ADDRSTRLEN];
      inet_ntop(AF_INET6, tmpAddrPtr, addressBuffer, INET6_ADDRSTRLEN);
      std::string sIfName = ifAddrStruct->ifa_name;
      if (sIfName == "eth0" || sIfName == "bond0") {
        sLocalIp = addressBuffer;
      }
      // Debugf("%s IP Address %s \n", ifAddrStruct->ifa_name, addressBuffer);
    }
    ifAddrStruct = ifAddrStruct->ifa_next;
  }
  if (ifAddr != NULL) {
    freeifaddrs(ifAddr);
  }
  return sLocalIp;
}

std::string NorthUtil::getLocalIpBySocket(std::string ip, int port) {
  std::string localIp = "";
  int sockfd = -1;
  sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sockfd == -1) {
    return "";
  }
  struct sockaddr_in server;
  memset(&server, 0, sizeof(sockaddr_in));
  server.sin_family = AF_INET;
  server.sin_port = htons(port);
  server.sin_addr.s_addr = inet_addr(ip.c_str());

  int rc = connect_timeout(sockfd, (struct sockaddr*)&server, sizeof(server), 2000);
  if (rc == -1) {
    close(sockfd);
    return "";
  }

  struct sockaddr client;
  socklen_t len = sizeof(client);
  if (getsockname(sockfd, (sockaddr*)&client, &len) == 0) {
    struct sockaddr_in* sin = (struct sockaddr_in*)(&client);
    int port = sin->sin_port;
    char addr_buff[INET_ADDRSTRLEN] = {0};
    void* temp = &(sin->sin_addr);
    if (inet_ntop(AF_INET, temp, addr_buff, INET_ADDRSTRLEN) == nullptr) {
      close(sockfd);
      return "";
    }
    localIp = addr_buff;
  }

  close(sockfd);
  return localIp;
}

int NorthUtil::GetSystemTimeCount() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds> tp =
      std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now());
  time_t timeCount = tp.time_since_epoch().count();
  return time(&timeCount);
}

}  // namespace xboard
}  // namespace xbrother
