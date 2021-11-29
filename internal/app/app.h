//
// Created by zhangyongchang on 2020/3/2.
//

#ifndef XBOARD_APP_H
#define XBOARD_APP_H

#include <string>
#include <unordered_map>
#include <map>
#include <functional>
#include <memory>

#include "Poco/JSON/Object.h"

#include "publisher.h"

namespace xbrother {

typedef std::function<int(const Poco::JSON::Object &, Poco::JSON::Object &, std::string &)> ApiJsonCallBack;

typedef std::function<int(const std::map<std::string, std::string> &, Poco::JSON::Object &,
                          std::string &)> ApiMapCallBack;

class IAppContext {
  public:
    IAppContext() {};

    virtual ~IAppContext() {};

    virtual bool GetConfig(const std::string &app_name, std::unordered_map<std::string, std::string> &params) = 0;

    virtual int RegisterApi(const std::string &api_uri, const ApiJsonCallBack &cb) = 0;

    virtual int RegisterApi(const std::string &api_uri, const ApiMapCallBack &cb) = 0;

    virtual int UnregisterApi(const std::string &api_uri) = 0;

    virtual int RegisterDataSubscriber(const std::string &app_name, std::shared_ptr<publisher::IPublisher> pub) = 0;

    virtual int UnregisterDataSubscriber(const std::string &app_name) = 0;

    virtual int CallApi(const std::string &api_uri, const Poco::JSON::Object &req_data, Poco::JSON::Object &res_data,
                        std::string &err_msg) = 0;

    virtual int CallApi(const std::string &api_uri, const std::map<std::string, std::string> &req_data,
                        Poco::JSON::Object &res_data, std::string &err_msg) = 0;
};

class IApp {
  public:
    IApp() {};

    virtual ~IApp() {};

    virtual bool Init(const std::shared_ptr<IAppContext> &context) = 0;

    virtual bool Start() = 0;

    virtual bool Stop() = 0;

    virtual std::string GetName() = 0;

    virtual std::string GetVersion() = 0;
};
} //xbrother
#endif //XBOARD_APP_H
