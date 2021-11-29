//
// Created by zhangyongchang on 2020/5/6.
//

#include "cm_http_ke.h"

#include "Poco/Dynamic/Var.h"
#include "Poco/JSON/Object.h"
#include "Poco/Dynamic/Struct.h"

#include "lib/log/log.h"

namespace xbrother {
namespace resource {

CMHttpKE::CMHttpKE() :
  port_(6211),
  timeout_(30000),
  per_count_(1000),
  retry_times_(3),
  addr_("127.0.0.1"),
  list_uri_("/api/v3/link/board/list"),
  info_uri_("/api/v3/link/board"),
  count_uri_("/api/v3/link/board/count") {

}

CMHttpKE::~CMHttpKE() {

}

bool CMHttpKE::Init(std::unordered_map<std::string, std::string> &params) {
  if (params.find("port") != params.end()) {
    port_ = atoi(params.at("port").c_str());
    if (port_ <= 0) {
      port_ = 80;
    }
  }
  if (params.find("ip") != params.end()) {
    addr_ = params.at("ip");
  }
  if (params.find("list_uri") != params.end()) {
    list_uri_ = params.at("list_uri");
  }
  if (params.find("info_uri") != params.end()) {
    info_uri_ = params.at("info_uri");
  }
  if (params.find("count_uri") != params.end()) {
    count_uri_ = params.at("count_uri");
  }
  if (params.find("timeout") != params.end()) {
    timeout_ = atoi(params.at("timeout").c_str());
    if (timeout_ <= 0) {
      timeout_ = 30000;
    }
  }
  if (params.find("retry_times") != params.end()) {
    retry_times_ = atoi(params.at("retry_times").c_str());
    if (retry_times_ <= 0) {
      retry_times_ = 3;
    }
  }

  if (params.find("per_count") != params.end()) {
    per_count_ = atoi(params.at("per_count").c_str());
    if (per_count_ <= 0) {
      per_count_ = 2000;
    }
  }
  return true;
}

void CMHttpKE::AddBoard(const std::unordered_map<std::string, std::string> &info) {
  std::shared_ptr<BoardItemJson> board = std::make_shared<BoardItemJson>();
  for (auto &item:info) {
    board->SetValue(item.first, item.second);
  }
  board->updateCollect();
  {
    std::lock_guard<std::mutex> lock(lock_);
    list_.push_back(board);
  }
}

void CMHttpKE::DelBoard(const std::string &resource_id) {
  std::lock_guard<std::mutex> lock(lock_);
  for (auto itr = list_.begin(); itr != list_.end(); ++itr) {
    if ((*itr)->ResourceID() == resource_id) {
      list_.erase(itr);
      break;
    }
  }
}

std::shared_ptr<IBoardItem> CMHttpKE::QueryBoardByResourceID(const std::string &resourceID) {
  try {
    if (resourceID.empty()) {
      Errorf("resource id empty");
      return nullptr;
    }
    if (resourceID[0] == 'd') {
      for (auto &item:list_) {
        if (item->ResourceID() == resourceID) {
          return item;
        }
      }
      return nullptr;
    }

    std::string info_json;
    int rem_retry = retry_times_;
    while (rem_retry > 0) {
      getInfoPoco(resourceID, info_json);
      rem_retry--;
      if (!info_json.empty()) {
        break;
      }
    }
    if (info_json.empty()) {
      Errorf("get %s info failed(retry times=%d)", resourceID.c_str(), retry_times_);
      return nullptr;
    }
    Poco::JSON::Parser parser;
    parser.parse(info_json);
    if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
      return nullptr;
    Poco::JSON::Object::Ptr item = parser.result().extract<Poco::JSON::Object::Ptr>();
    return parseBoard(item);
  } catch (...) {
    Errorf("http QueryBoardByResourceID exception");
  }
  return nullptr;
}

bool CMHttpKE::GetAllBoards(BoardItems &items) {
  try {
//    auto total_count = getBoardCount();
//    if (total_count < 0) {
//      Errorf("get board count failed");
//      return false;
//    }
    std::string json_data;
    if (!getListPoco(1, per_count_, json_data)) {
      Fatalf("get all boards failed");
      return false;
    }
    if (json_data.empty()) {
      Warnf("GetAllBoard data is empty");
      return true;
    }
    Poco::JSON::Parser parser;
    parser.parse(json_data);
    if (parser.result().type() != typeid(Poco::JSON::Object::Ptr)) {
      Errorf("get all board error json parse failed");
      return false;
    }
    Poco::JSON::Object::Ptr root_json = parser.result().extract<Poco::JSON::Object::Ptr>();
    if (root_json->size() == 0 || root_json->get("devices").isEmpty()) {
      Errorf("get all board error json parse failed: devices is not found");
      return false;
    }
    Poco::JSON::Array::Ptr board_list = root_json->getArray("devices");
    for (auto i = board_list->begin(); i != board_list->end(); i++) {
      Poco::JSON::Object::Ptr board_json = i->extract<Poco::JSON::Object::Ptr>();
      auto board = parseBoard(board_json);
      if (board != nullptr)
        items.push_back(board);
    }
  } catch (...) {
    Errorf("http GetAllBoards exception");
  }
  return true;
}

std::shared_ptr<BoardItemJson> CMHttpKE::parseBoard(Poco::JSON::Object::Ptr data) {
  if (data->size() == 0) {
    return nullptr;
  }
  if (data->get("resource_id").isEmpty()) {
    return nullptr;
  }
  std::shared_ptr<BoardItemJson> board = std::make_shared<BoardItemJson>();
  for (auto &key_name: data->getNames()) {
    if (key_name == "device_type") {
      Infof("device_type change to board_type");
      board->SetValue("board_type", data->get(key_name).toString());
    }
    board->SetValue(key_name, data->get(key_name).toString());
  }
  board->updateCollect();
  return board;
}

void CMHttpKE::getInfo(const std::string &resourceID, std::string &info) {
  handy::HttpRequest req;
  xbrother::httpClient cmdbClient(addr_, port_, timeout_);
  auto resq = cmdbClient.GET(info_uri_ + "?resource_id=" + resourceID, req);
  Infof("get info %s  %s %s", req.method.c_str(), req.query_uri.c_str(), req.uri.c_str());
  if (resq.status != 200) {
    Errorf("%s get info failed http cmdb return %d", resourceID.c_str(), resq.status);
    return;
  }
  if (resq.body.empty()) {
    Errorf("%s get info failed http body is empty", resourceID.c_str());
    return;
  }
  info = resq.body;
}

void CMHttpKE::getInfoPoco(const std::string &resourceID, std::string &info) {
  http_poco_client cmdbClient(addr_, static_cast<unsigned short>(port_), timeout_);
  std::string url = info_uri_ + "?resource_id=" + resourceID;
  Infof("get info poco %s", url.c_str());
  bool res = cmdbClient.GET(url, "", info);
  if (!res) {
    Errorf("get board(%s) failed ", url.c_str());
    return;
  }
  if (info.empty()) {
    Errorf("get board(%s) failed http body is empty", url.c_str());
  }
}

int CMHttpKE::getBoardCount() {
  handy::HttpRequest req;
  xbrother::httpClient cmdbClient(addr_, port_, timeout_);
  auto resq = cmdbClient.GET(count_uri_, req);
  if (resq.status != 200) {
    Errorf("get board count failed http cmdb return %d", resq.status);
    return -1;
  }
  if (resq.body.empty()) {
    Errorf("get board count failed http cmdb return %dy", resq.status);
    return -1;
  }
  Poco::JSON::Parser parser;
  parser.parse(resq.body);
  if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
    return -1;
  Poco::JSON::Object::Ptr item = parser.result().extract<Poco::JSON::Object::Ptr>();
  if (item->size() == 0 || item->get("count").isEmpty()) {
    return -1;
  }
  return atoi(item->get("count").toString().c_str());
}

bool CMHttpKE::getList(int num, int size, std::string &info) {
  handy::HttpRequest req;
  xbrother::httpClient cmdbClient(addr_, port_, timeout_);
  auto resp = cmdbClient.GET(list_uri_ + "?number=" + std::to_string(num) + "&size=" + std::to_string(size), req);
  Infof("get list %s  %s %s", req.method.c_str(), req.query_uri.c_str(), req.uri.c_str());
  if (resp.status != 200) {
    Errorf("GetAllBoards failed http cmdb return %d", resp.status);
    return false;
  }
  if (resp.body.empty()) {
    Errorf("GetAllBoards(%s) failed http body is empty", req.uri.c_str());
    return false;
  }
  info = resp.body;
  return true;
}

bool CMHttpKE::getListPoco(int num, int size, std::string &info) {
  http_poco_client cmdbClient(addr_, static_cast<unsigned short>(port_), timeout_);
  std::string url = list_uri_ + "?number=" + std::to_string(num) + "&size=" + std::to_string(size);
  Infof("get list poco %s", url.c_str());
  return cmdbClient.GET(url, "", info);
}


} // namespace resource
} // namespace xbrother

