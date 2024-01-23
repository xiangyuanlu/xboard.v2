#include "pkg/cmdbapi/cm_http_ke.h"

#include "pkg/error/error_code.h"
#include "pkg/util/addr/addr_convert.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace resource {

CMHttpKE::CMHttpKE()
    : port_(6211),
      timeout_(30000),
      retry_times_(3),
      per_count_(1000),
      addr_("127.0.0.1"),
      list_uri_("/api/v3/link/board/list"),
      info_uri_("/api/v3/link/board"),
      bis(std::make_shared<BoardItems4KE>()) {}

CMHttpKE::~CMHttpKE() {}

int CMHttpKE::Init(const std::unordered_map<std::string, std::string> &params) {
  if (params.find("port") != params.end()) {
    port_ = atoi(params.at("port").c_str());
    if (port_ <= 0) {
      port_ = 80;
    }
  }

  if (params.find("ip") != params.end()) {
    auto addrTmp = params.at("ip");
    if (addrTmp.find("xboardmanagement") != std::string::npos) {
      auto vecIps = util::GetIpFromNslookup(addrTmp);
      if (!vecIps.empty()) {
        addrTmp = vecIps.back();
      }
    }
    addr_ = addrTmp;
  }

  if (params.find("list_uri") != params.end()) {
    list_uri_ = params.at("list_uri");
  }

  if (params.find("info_uri") != params.end()) {
    info_uri_ = params.at("info_uri");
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

  return SUCCESS_X;
}

int CMHttpKE::Init(const std::string &path, const std::string &ip, int port, int retry_times, int timeout, int per_count, const std::string &list_uri,
                   const std::string &info_uri, const std::string &count_uri) {
  port_ = port;
  if (port_ <= 0) {
    port_ = 80;
  }

  auto addrTmp = ip;
  if (addrTmp.find("xboardmanagement") != std::string::npos) {
    auto vecIps = util::GetIpFromNslookup(addrTmp);
    if (!vecIps.empty()) {
      addrTmp = vecIps.back();
    }
  }
  addr_ = addrTmp;

  list_uri_ = list_uri;
  info_uri_ = info_uri;

  timeout_ = timeout;
  if (timeout_ <= 0) {
    timeout_ = 30000;
  }

  retry_times_ = retry_times;
  if (retry_times_ <= 0) {
    retry_times_ = 3;
  }

  per_count_ = per_count;
  if (per_count_ <= 0) {
    per_count_ = 2000;
  }
  return SUCCESS_X;
}

std::shared_ptr<IBoardItem> CMHttpKE::QueryBoardByResourceID(const std::string &resourceID) {
  if (resourceID.empty()) {
    return nullptr;
  }

  //返回设备对应配置信息
  if (resourceID[0] == 'd') {
    std::lock_guard<std::mutex> lock(lock_);
    for (auto i = bis->boards.begin(); i != bis->boards.end(); i++) {
      if (i->resource_id == resourceID) {
        return std::make_shared<BoardItem4KE>(*i);
      }
    }
    return nullptr;
  }

  //访问xcmdb获取单个设备配置信息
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
  std::shared_ptr<BoardItem4KE> bi = std::make_shared<BoardItem4KE>();
  xpack::json::decode(info_json, *bi);
  if (bi->resource_id != resourceID) {
    return nullptr;
  }

  return bi;
}

int CMHttpKE::GetAllBoards(std::shared_ptr<IBoardItems> &items) {
  //访问xcmdb获取全量设备配置信息
  std::string json_data;
  int ret = getList(1, per_count_, json_data);
  if (ret != SUCCESS_X) {
    return ret;
  }

  std::shared_ptr<BoardItems4KE> tmpbis = std::make_shared<BoardItems4KE>();
  xpack::json::decode(json_data, *tmpbis);
  items = tmpbis;
  return SUCCESS_X;
}

void CMHttpKE::getInfo(const std::string &resourceID, std::string &info) {
  std::string url = "http://" + addr_ + ":" + std::to_string(port_) + info_uri_ + "?resource_id=" + resourceID;
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> _{nullptr, [&](auto &&) { cli->close(); }};
  auto resp = cli->get(url, timeout_);
  if (resp.status != 200) {
    return;
  }
  if (resp.resp_body.empty()) {
    return;
  }

  info = resp.resp_body;
}

int CMHttpKE::getList(int num, int size, std::string &info) {
  std::string url = "http://" + addr_ + ":" + std::to_string(port_) + list_uri_ + "?number=" + std::to_string(num) +
                    "&size=" + std::to_string(size);
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> _{nullptr, [&](auto &&) { cli->close(); }};
  auto resp = cli->get(url, timeout_);

  if (resp.status != 200) {
    Error("getList error,url={},status={}", url, resp.status);
    return RESOURCE_GET_ERROR;
  }
  if (resp.resp_body.empty()) {
    return RESOURCE_EMPTY_ERROR;
  }

  info = resp.resp_body;
  return SUCCESS_X;
}

void CMHttpKE::AddBoard(IBoardItem &info) {  //此接口对外提供，存在并发修改
  {
    std::lock_guard<std::mutex> lock(lock_);
    bis->boards.push_back(BoardItem4KE(info));
  }
}

void CMHttpKE::DelBoard(const std::string &resource_id) {  //此接口对外提供，存在并发修改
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
