//
// Created by zhangyongchang on 2019/8/16.
//

#include "cm_http.h"

#include "Poco/JSON/Parser.h"
#include "Poco/Dynamic/Struct.h"

#include "lib/log/log.h"

namespace xbrother {
namespace resource {
CMHttp::CMHttp() :
  port_(80),
  addr_("127.0.0.1"),
  list_uri_("/api/v3/xboard/device/list"),
  info_uri_("/api/v3/xboard/device/info"),
  timeout_(30000),
  retry_times_(3) {

}

CMHttp::~CMHttp() {

}

std::shared_ptr<IBoardItem> CMHttp::QueryBoardByResourceID(const std::string &resourceID) {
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
      getInfo(resourceID, info_json);
      rem_retry --;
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
    if (item->size() == 0) {
      return nullptr;
    }
    if (item->get("resource_id").isEmpty() || resourceID != item->get("resource_id").toString()) {
      return nullptr;
    }
    std::shared_ptr<BoardItemJson> board = std::make_shared<BoardItemJson>();
    for (auto &key_name: item->getNames()) {
      board->SetValue(key_name, item->get(key_name).toString());
    }
    board->updateCollect();
    return board;
  } catch (...) {
    Errorf("http QueryBoardByResourceID exception");
  }
  return nullptr;
}

bool CMHttp::GetAllBoards(BoardItems &items) {
  try {
    handy::HttpRequest req;
    xbrother::httpClient cmdbClient(addr_, port_, timeout_);
    auto resq = cmdbClient.GET(list_uri_, req);
    if (resq.status != 200) {
      Errorf("GetAllBoards failed http cmdb return %d", resq.status);
      return false;
    }
    if (resq.body.empty()) {
      Errorf("GetAllBoards failed http body is empty");
      return false;
    }
    Poco::JSON::Parser parser;
    parser.parse(resq.body);
    if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
      return false;
    Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
    if (obj->size() == 0) {
      return false;
    }
    Poco::JSON::Array::Ptr boards = obj->getArray("boards");
    for (auto i = boards->begin(); i != boards->end(); i++) {
      Poco::JSON::Object::Ptr item = i->extract<Poco::JSON::Object::Ptr>();
      Poco::DynamicStruct ds = *item;
      if (ds["resource_id"].isEmpty() || ds["protocol"].isEmpty() || ds["transfer"].isEmpty()) {
        //
        continue;
      }
      std::shared_ptr<BoardItemJson> board = std::make_shared<BoardItemJson>();
      for (auto j = item->begin(); j != item->end(); j++) {
        board->SetValue(j->first, j->second.convert<std::string>());
      }
      board->updateCollect();
      items.push_back(board);
    }
  } catch (...) {
    Errorf("http GetAllBoards exception");
  }
  return true;
}

void CMHttp::getInfo(const std::string &resourceID, std::string &info) {
  handy::HttpRequest req;
  xbrother::httpClient cmdbClient(addr_, port_, timeout_);
  auto resq = cmdbClient.GET(info_uri_ + "?resource_id=" + resourceID, req);
  if (resq.status != 200) {
    Errorf("%s get info failed http cmdb return %d", resourceID.c_str(), resq.status);
    return ;
  }
  if (resq.body.empty()) {
    Errorf("%s get info failed http body is empty", resourceID.c_str());
    return ;
  }
  info = resq.body;
}

bool CMHttp::Init(std::unordered_map<std::string, std::string> &params) {
  if (params.find("port") != params.end()) {
    port_ = atoi(params.at("port").c_str());
    if (port_ == 0) {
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
  if (params.find("timeout") != params.end()) {
    timeout_ = atoi(params.at("timeout").c_str());
    if (timeout_ == 0) {
      timeout_ = 30000;
    }
  }
  if (params.find("retry_times") != params.end()) {
    retry_times_ = atoi(params.at("retry_times").c_str());
    if (retry_times_ == 0) {
      retry_times_ = 3;
    }
  }

  return true;
}

void CMHttp::AddBoard(const std::unordered_map<std::string, std::string> &info) {
  std::shared_ptr<BoardItemJson> board = std::make_shared<BoardItemJson>();
  for (auto &item:info) {
    board->SetValue(item.first, item.second);
  }
  board->updateCollect();
  list_.push_back(board);
}

void CMHttp::DelBoard(const std::string &resource_id) {
  for (auto itr=list_.begin(); itr != list_.end(); ++itr) {
    if ((*itr)->ResourceID() == resource_id) {
      list_.erase(itr);
      break;
    }
  }
}
} // namespace resource
} // namespace xbrother