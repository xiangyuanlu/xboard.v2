//
// Created by zhangyongchang on 2020/2/26.
//

#include "interface_transfer.h"


#include "lib/types/error_code.h"

namespace xbrother {
namespace xboard {
InterfaceTransfer::InterfaceTransfer() {

}

InterfaceTransfer::~InterfaceTransfer() {

}

int InterfaceTransfer::RegisterApi(const std::string &api_uri, const ApiJsonCallBack &cb) {
  std::lock_guard<std::mutex> lock(lock_);
  if (json_cb_.find(api_uri) != json_cb_.end()) {
    return REGISTERED_ERROR;
  }
  json_cb_[api_uri] = cb;
  return SUCCESS_X;
}

int InterfaceTransfer::RegisterApi(const std::string &api_uri, const ApiMapCallBack &cb) {
  std::lock_guard<std::mutex> lock(lock_);
  if (map_cb_.find(api_uri) != map_cb_.end()) {
    return REGISTERED_ERROR;
  }
  map_cb_[api_uri] = cb;
  return SUCCESS_X;
}

int InterfaceTransfer::UnregisterApi(const std::string &api_uri) {
  std::lock_guard<std::mutex> lock(lock_);
  if (map_cb_.find(api_uri) != map_cb_.end()) {
    map_cb_.erase(api_uri);
  }
  if (json_cb_.find(api_uri) != json_cb_.end()) {
    json_cb_.erase(api_uri);
  }
  return SUCCESS_X;
}

int
InterfaceTransfer::CallApi(const std::string &api_uri, const Poco::JSON::Object &req_data, Poco::JSON::Object &res_data,
                           std::string &err_msg) {
  if (json_cb_.find(api_uri) == json_cb_.end()) {
    return REGISTERED_ERROR;
  }
  try {
    return json_cb_[api_uri](req_data, res_data, err_msg);
  } catch (...) {
    return CALL_API_ERROR;
  }
}

int InterfaceTransfer::CallApi(const std::string &api_uri, const std::map<std::string, std::string> &req_data,
                               Poco::JSON::Object &res_data, std::string &err_msg) {
  if (map_cb_.find(api_uri) == map_cb_.end()) {
    return REGISTERED_ERROR;
  }
  try {
    return map_cb_[api_uri](req_data, res_data, err_msg);
  } catch (...) {
    return CALL_API_ERROR;
  }
}

} //xboard
} //xbrother