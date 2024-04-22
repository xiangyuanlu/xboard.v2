#include "pkg/cmdbapi/cm_http.h"

#ifdef CMAKE_INCLUDE_CMDB
#include <iostream>
#else
#include "pkg/util/net/http/http_client/http_client.h"
#include "third_party/handy/handy/handy.h"
#endif

#include "pkg/error/error_code.h"

namespace xbrother {
namespace resource {

CMHttp::CMHttp()
    : port_(80),
      timeout_(30000),
      retry_times_(3),
      addr_("127.0.0.1"),
      list_uri_("/api/v3/xboard/device/list"),
      info_uri_("/api/v3/xboard/device/info"),
      bis(std::make_shared<BoardItems>()) {}

CMHttp::~CMHttp() {}

int CMHttp::Init(const std::unordered_map<std::string, std::string> &params) {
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

  return SUCCESS_X;
}

int CMHttp::Init(const std::string &path, const std::string &ip, int port, int retry_times, int timeout, int per_count, const std::string &list_uri,
                 const std::string &info_uri, const std::string &count_uri) {
  port_ = port;
  if (port == 0) {
    port_ = 80;
  }

  addr_ = ip;
  list_uri_ = list_uri;
  info_uri_ = info_uri;

  timeout_ = timeout;
  if (timeout_ == 0) {
    timeout_ = 30000;
  }

  retry_times_ = retry_times;
  if (retry_times_ == 0) {
    retry_times_ = 3;
  }

  return SUCCESS_X;
}

std::shared_ptr<IBoardItem> CMHttp::QueryBoardByResourceID(const std::string &resourceID) {
  if (resourceID.empty()) {
    return nullptr;
  }

  //返回设备对应配置信息
  if (resourceID[0] == 'd') {
    std::lock_guard<std::mutex> lock(lock_);
    for (auto i = bis->boards.begin(); i != bis->boards.end(); i++) {
      if (i->resource_id == resourceID) {
        return std::make_shared<BoardItem>(*i);
      }
    }
    return nullptr;
  }

  //访问xweb获取单个设备配置信息
  std::string info_json;
  int rem_retry = retry_times_;
  while (rem_retry > 0) {
    getInfo(resourceID, info_json);
    rem_retry--;
    if (!info_json.empty()) {
      break;
    }
  }

  if (info_json.empty()) {
    return nullptr;
  }

  //将配置信息转成结构
  std::shared_ptr<BoardItem> bi = std::make_shared<BoardItem>();
  xpack::json::decode(info_json, *bi);
  if (bi->resource_id != resourceID) {
    return nullptr;
  }

  return bi;
}

int CMHttp::GetAllBoards(std::shared_ptr<IBoardItems> &items) {
#ifdef CMAKE_INCLUDE_CMDB

  std::string url =
      "http://" + addr_ + ":" + std::to_string(port_) + list_uri_;  // NOSONAR
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> _{nullptr, [&](auto &&) { cli->close(); }};
  cinatra::response_data resp = cli->get(url, (size_t)30);
#else
  handy::HttpRequest req;
  xbrother::httpClient cmdbClient(addr_, port_, timeout_);

  //访问xweb获取所有设备配置信息
  auto resp = cmdbClient.GET(list_uri_, req);
#endif

  if (resp.status != 200) {
    return RESOURCE_GET_ERROR;
  }

#ifdef CMAKE_INCLUDE_CMDB
  if (resp.resp_body.empty()) {
#else
  if (resp.body.empty()) {
#endif
    return RESOURCE_EMPTY_ERROR;
  }

  std::shared_ptr<BoardItems> tmpbis = std::make_shared<BoardItems>();

#ifdef CMAKE_INCLUDE_CMDB
  std::string resp_body = std::string(resp.resp_body.begin(), resp.resp_body.end());
  xpack::json::decode(resp_body, *tmpbis);
#else
  xpack::json::decode(resp.body, *tmpbis);
#endif

  items = tmpbis;
  return SUCCESS_X;
}

void CMHttp::getInfo(const std::string &resourceID, std::string &info) {
#ifdef CMAKE_INCLUDE_CMDB
  std::string url = "http://" + addr_ + ":" + std::to_string(port_) +
                    info_uri_ + "?resource_id=" + resourceID;  // NOSONAR
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> _{nullptr, [&](auto &&) { cli->close(); }};
  auto resp = cli->get(url, timeout_);
#else
  handy::HttpRequest req;
  xbrother::httpClient cmdbClient(addr_, port_, timeout_);

  //访问xweb获取单个设备配置信息
  auto resp = cmdbClient.GET(info_uri_ + "?resource_id=" + resourceID, req);
#endif

  if (resp.status != 200) {
    return;
  }
#ifdef CMAKE_INCLUDE_CMDB
  if (resp.resp_body.empty()) return;
  info = resp.resp_body;
#else
  if (resp.body.empty()) return;
  info = resp.body;
#endif
}

void CMHttp::AddBoard(IBoardItem &info) {  //此接口对外提供，存在并发修改
  std::lock_guard<std::mutex> lock(lock_);
  bis->boards.push_back(BoardItem(info));
}

void CMHttp::DelBoard(const std::string &resource_id) {  //此接口对外提供，存在并发修改
  std::lock_guard<std::mutex> lock(lock_);
  for (auto itr = bis->boards.begin(); itr != bis->boards.end(); ++itr) {
    if (itr->resource_id == resource_id) {
      bis->boards.erase(itr);
      break;
    }
  }
}

}  // namespace resource
}  // namespace xbrother
