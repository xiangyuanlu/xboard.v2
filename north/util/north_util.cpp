#include "north_util.h"

#include <nlohmann/json.hpp>
using namespace internal::pkg::proto::north;
using namespace internal::pkg::proto::event;

namespace xbrother {
namespace xboard {
NorthUtil::NorthUtil(/* args */) {}

NorthUtil::~NorthUtil() {}

std::string NorthUtil::EncodeByProtobuf(std::shared_ptr<SpotValue> boardInfo,
                                        std::shared_ptr<std::vector<SpotValue>> spotValue) {
  ValpkgBundle vb;
  auto header = vb.add_valpkgs();
  header->set_resource_id(boardInfo->resource_id.c_str());
  header->set_timestamp(boardInfo->timestamp);
  header->set_status(boardInfo->status);
  header->set_value(boardInfo->value.c_str());
  // header->set_quality(boardInfo->quality);
  // header->set_timestamp_ms(boardInfo->time_ms);
  // header->set_labels(boardInfo->labels);

  for (auto& m : (*spotValue)) {
    auto body = vb.add_valpkgs();
    body->set_resource_id(m.resource_id.c_str());
    body->set_timestamp(m.collect_ms/1000);
    body->set_status(m.status);
    body->set_value(m.value.c_str());
    body->set_quality(m.quality);
    body->set_timestamp_ms(m.collect_ms);
    body->set_labels(m.labels);
    body->set_data_timestamp_ms(m.time_ms);
    body->set_substitute(m.reserve3);
    body->set_simulation(m.reserve4);
  }
  return vb.SerializeAsString();
}

std::string NorthUtil::EncodeByJson(std::shared_ptr<SpotValue> boardInfo,
                                    std::shared_ptr<std::vector<SpotValue>> spotValue) {
  nlohmann::ordered_json jsData;
  // nlohmann::json jsData;
  // jsData.emplace_back("resource_id", boardInfo->resource_id);
  // jsData.emplace_back("real_value", boardInfo->value);
  // jsData.emplace_back("timestamp", boardInfo->timestamp);
  // jsData.emplace_back("status", boardInfo->status);

  jsData["resource_id"] = boardInfo->resource_id;
  jsData["value"] = boardInfo->value;
  jsData["timestamp"] = boardInfo->timestamp;
  jsData["status"] = boardInfo->status;
  auto spots = nlohmann::ordered_json::array();
  for (int i = 0; i < (*spotValue).size(); i++) {
    // spots[i].emplace_back("resource_id", (*spotValue)[i].resource_id);
    // spots[i].emplace_back("real_value", (*spotValue)[i].value);
    // spots[i].emplace_back("timestamp", (*spotValue)[i].timestamp);
    // spots[i].emplace_back("status", (*spotValue)[i].status);
    // spots[i].emplace_back("timestamp_ms", (*spotValue)[i].time_ms);
    // spots[i].emplace_back("quality", (*spotValue)[i].quality);

    spots[i]["resource_id"] = (*spotValue)[i].resource_id;
    spots[i]["value"] = (*spotValue)[i].value;
    spots[i]["timestamp"] = (*spotValue)[i].collect_ms/1000;
    spots[i]["labels"] = (*spotValue)[i].labels;
    spots[i]["status"] = (*spotValue)[i].status;
    spots[i]["timestamp_ms"] = (*spotValue)[i].collect_ms;
    spots[i]["quality"] = (*spotValue)[i].quality;
    spots[i]["data_timestamp_ms"] = (*spotValue)[i].time_ms;
    spots[i]["substitute"] = (*spotValue)[i].reserve3;
    spots[i]["simulation"] = (*spotValue)[i].reserve4;
  }

  // jsData.emplace_back("spots", spots);
  jsData["spots"] = spots;
  return jsData.dump(4);

  // rapidjson::StringBuffer sb;
  // rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
  // writer.StartObject();
  // //设备信息
  // writer.Key("resource_id");
  // writer.String(boardInfo->resource_id.c_str());
  // writer.Key("real_value");
  // writer.String(boardInfo->value.c_str());
  // writer.Key("timestamp");
  // writer.Int64(boardInfo->timestamp);
  // writer.Key("status");
  // writer.Int((int)boardInfo->status);
  // // writer.Key("timestamp_ms");
  // // writer.Int64(0);
  // // writer.Key("quality");
  // // writer.Int(0);
  // // writer.Key("labels");
  // // writer.Int(0);
  // //测点信息
  // writer.Key("spots");
  // writer.StartArray();
  // std::string lab_str = "{}";
  // for (int i = 0; i < (*spotValue).size(); i++) {
  //   writer.StartObject();
  //   writer.Key("resource_id");
  //   writer.String((*spotValue)[i].resource_id.c_str());
  //   writer.Key("real_value");
  //   writer.String((*spotValue)[i].value.c_str());
  //   writer.Key("timestamp");
  //   writer.Int64((*spotValue)[i].timestamp);
  //   writer.Key("status");
  //   writer.Int((int)(*spotValue)[i].status);
  //   writer.Key("timestamp_ms");
  //   writer.Int64((*spotValue)[i].time_ms);
  //   writer.Key("quality");
  //   writer.Int((*spotValue)[i].quality);
  //   writer.Key("labels");
  //   writer.StartObject();
  //   switch ((*spotValue)[i].labels) {
  //     case 1:
  //       writer.Key("test");
  //       writer.String("true");
  //       break;
  //     case 2:
  //       writer.Key("source");
  //       writer.String("substituted");
  //       break;
  //     case 3:
  //       writer.Key("blocked");
  //       writer.String("true");
  //       break;
  //     default:
  //       break;
  //   }
  //   writer.EndObject();
  //   writer.EndObject();
  // }
  // writer.EndArray();
  // writer.EndObject();
  // return sb.GetString();
}

std::string NorthUtil::EncodeEventToJS(std::shared_ptr<EventInfo> eventInfo) {
  /*rapidjson::StringBuffer sb;
  rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
  writer.StartObject();
  //设备信息
  writer.Key("guid");
  writer.String(eventInfo->guid.c_str());
  writer.Key("resource_id");
  writer.String(eventInfo->resourceId.c_str());
  writer.Key("round_cycle");
  writer.StartArray();
  {
    writer.StartObject();
    writer.Key("status");
    writer.Int((int)eventInfo->state.status);
    writer.Key("timestamp");
    writer.Int64((int)eventInfo->state.createtime);
    writer.Key("processor");
    writer.String(eventInfo->state.processor.c_str());
    writer.Key("snapshot");
    writer.String(eventInfo->state.snapshot.c_str());
    writer.Key("description");
    writer.String(eventInfo->state.description.c_str());
    writer.EndObject();
  }
  writer.EndArray();
  writer.Key("life_cycle");
  writer.StartArray();
  {
    writer.StartObject();
    writer.Key("status");
    writer.Int((int)eventInfo->state.status);
    writer.Key("timestamp");
    writer.Int64((int)eventInfo->state.createtime);
    writer.Key("processor");
    writer.String(eventInfo->state.processor.c_str());
    writer.Key("snapshot");
    writer.String(eventInfo->state.snapshot.c_str());
    writer.Key("description");
    writer.String(eventInfo->state.description.c_str());
    // map
    writer.EndObject();
  }
  writer.EndArray();
  writer.Key("system_type");
  writer.String(eventInfo->systemType.c_str());
  writer.Key("level");
  writer.Int((int)eventInfo->level);
  writer.Key("type");
  writer.Int((int)eventInfo->type);
  writer.Key("category");
  writer.Int((int)eventInfo->category);
  writer.Key("sub_category");
  writer.Int((int)eventInfo->subCategory);
  writer.Key("produce_reason");
  writer.Int((int)eventInfo->produceReason);
  writer.Key("suggest");
  writer.String(eventInfo->suggest.c_str());
  writer.Key("labels");
  writer.String(eventInfo->labels.c_str());
  writer.Key("resource_info");
  {
    writer.StartObject();
    writer.Key("location");
    writer.String(eventInfo->resourceInfo.location.c_str());
    writer.Key("location_display_name");
    writer.String(eventInfo->resourceInfo.locationDisplayName.c_str());
    writer.Key("device_id");
    writer.String(eventInfo->resourceInfo.deviceID.c_str());
    writer.Key("name");
    writer.String(eventInfo->resourceInfo.name.c_str());
    writer.Key("extends");
    writer.String(eventInfo->resourceInfo.name.c_str());
    writer.EndObject();
  }
  writer.EndObject();
  return sb.GetString();*/
  return "";
}

std::string NorthUtil::EncodeEventToPB(std::shared_ptr<EventInfo> eventInfo) {
  EventContent evDes;
  evDes.set_guid(eventInfo->guid);
  evDes.set_resource_id(eventInfo->resourceId);

  auto lifeCycle = evDes.add_life_cycle();
  lifeCycle->set_status(EventStatus(eventInfo->state.status));
  lifeCycle->set_timestamp(eventInfo->state.createtime);
  lifeCycle->set_source(eventInfo->state.processor);
  lifeCycle->set_source_display_name(eventInfo->state.description);
  lifeCycle->set_snapshot(eventInfo->state.snapshot);
  lifeCycle->set_description(eventInfo->state.description);

  evDes.set_system_type(eventInfo->systemType);
  evDes.set_level(EventLevel(eventInfo->level));
  evDes.set_type(EventType(eventInfo->type));
  evDes.set_category(EventCategory(eventInfo->category));
  evDes.set_sub_category(EventSubCategory(eventInfo->subCategory));
  evDes.set_produce_reason(EventProduceReason(eventInfo->produceReason));
  evDes.set_suggest(eventInfo->suggest);
  auto resourceInfo = evDes.mutable_resource_info();
  resourceInfo->set_location(eventInfo->resourceInfo.location);
  resourceInfo->set_location_display_name(eventInfo->resourceInfo.locationDisplayName);
  resourceInfo->set_device_type(eventInfo->resourceInfo.deviceID);
  resourceInfo->set_name(eventInfo->resourceInfo.name);
  auto resMap = resourceInfo->mutable_extends();

  std::string ret;
  nlohmann::ordered_json jsData;
  jsData["guid"] = eventInfo->guid;
  jsData["resource_id"] = eventInfo->resourceId;
  jsData["system_type"] = eventInfo->systemType;
  jsData["level"] = EventLevel(eventInfo->level);
  jsData["type"] = EventType(eventInfo->type);
  jsData["category"] = EventCategory(eventInfo->category);
  jsData["sub_category"] = EventSubCategory(eventInfo->subCategory);
  jsData["produce_reason"] = EventProduceReason(eventInfo->produceReason);
  jsData["suggest"] = eventInfo->suggest;

  nlohmann::ordered_json lifeCycleData;
  lifeCycleData["status"] = EventStatus(eventInfo->state.status);
  lifeCycleData["timestamp"] = EventStatus(eventInfo->state.createtime);
  lifeCycleData["source"] = eventInfo->state.processor;
  lifeCycleData["source_display_name"] = eventInfo->state.description;
  lifeCycleData["snapshot"] = eventInfo->state.snapshot;
  lifeCycleData["description"] = eventInfo->state.description;

  nlohmann::ordered_json resourceInfoData;
  resourceInfoData["location"] = eventInfo->resourceInfo.location;
  resourceInfoData["location_display_name"] =
      eventInfo->resourceInfo.locationDisplayName;
  resourceInfoData["device_type"] = eventInfo->resourceInfo.deviceID;
  resourceInfoData["name"] = eventInfo->resourceInfo.name;

  jsData["life_cycle"] = lifeCycleData;
  jsData["resource_info"] = resourceInfoData;
  try {
    ret = jsData.dump(4);
  } catch (const std::exception& e) {
    Error("event json error {}", e.what());
  }

  return ret;
}

bool NorthUtil::CheckTF() {
  FILE* pp = popen("cat /proc/mounts | grep \"/media/mmcblk\"", "r");
  if (!pp) {
    Errorf("SetOption openFile Failed");
    return false;
  } else {
    char tmp[1024];
    if (fgets(tmp, sizeof(tmp), pp) != NULL) {
      Info("CheckTF, TF Card:%s", tmp);
    } else {
      Error("CheckTF, None TF Card ");
      pclose(pp);
      return false;
    }
  }
  pclose(pp);
  return true;
}

int64_t NorthUtil::GetCurTime_ms() {
  timeval tv;
  gettimeofday(&tv, 0);
  return (int64_t)tv.tv_sec * 1000 + (int64_t)tv.tv_usec / 1000;
}

int connect_timeout(int sockfd, struct sockaddr* serv_addr, int addrlen,
                    int timeout_ms) {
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
      return -1;
    } else if (0 == n) {
      // 超时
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
