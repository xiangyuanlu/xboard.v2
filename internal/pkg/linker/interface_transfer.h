//
// Created by zhangyongchang on 2020/2/26.
//

#ifndef XBOARD_INTERFACE_TRANSFER_H
#define XBOARD_INTERFACE_TRANSFER_H

#include <unordered_map>
#include <mutex>

#include "lib/types/app.h"

namespace xbrother {
namespace xboard {
class InterfaceTransfer {
  public:
    InterfaceTransfer();

    ~InterfaceTransfer();

    virtual int RegisterApi(const std::string &api_uri, const ApiJsonCallBack &cb);

    virtual int RegisterApi(const std::string &api_uri, const ApiMapCallBack &cb);

    virtual int UnregisterApi(const std::string &api_uri);

    virtual int CallApi(const std::string &api_uri, const Poco::JSON::Object &req_data, Poco::JSON::Object &res_data,
                        std::string &err_msg);

    virtual int CallApi(const std::string &api_uri, const std::map<std::string, std::string> &req_data,
                        Poco::JSON::Object &res_data, std::string &err_msg);

  private:
    std::mutex lock_;
    std::unordered_map<std::string,ApiJsonCallBack> json_cb_;
    std::unordered_map<std::string,ApiMapCallBack> map_cb_;
};

} //xboard
} //xbrother

#endif //XBOARD_INTERFACE_TRANSFER_H
