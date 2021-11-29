//
// Created by zhangyongchang on 2019/12/9.
//

#include "north_app.h"

#include <exception>
#include <dlfcn.h>

#include "Poco/JSON/Parser.h"
#include "Poco/FileStream.h"

#include "lib/log/log.h"
#include "lib/types/app_uri.h"
#include "lib/types/error_code.h"

namespace xbrother {
namespace xboard {

NorthApp::NorthApp() :
  flag_(false),
  north_(nullptr),
  handle_(nullptr),
  func_handle_(nullptr),
  context_(nullptr){

}

NorthApp::~NorthApp() {
  Stop();
  context_ = nullptr;
}

bool NorthApp::Init(const std::shared_ptr<IAppContext> &context){
  std::unordered_map<std::string, std::string> params;
  context_ = context;
  context_->GetConfig("", params);
  if (params.empty() || params.find("flag") == params.end()) {
    flag_ = false;
    Warnf("north app not enabled");
    return true;
  }
  //
  if (atoi(params.find("flag")->second.c_str()) == 0) {
    flag_ = false;
    Warnf("north app not enabled");
    return true;
  }
  flag_ = true;
  if (params.find("plugin_path") == params.end() || params.find("config_path") == params.end()) {
    return false;
  }
  so_path_ = params.find("plugin_path")->second;
  config_path_ = params.find("config_path")->second;

  return read_config();
}

bool NorthApp::Start() {
  if (!flag_) {
    Warnf("north app not enabled");
    return true;
  }
  std::lock_guard<std::mutex> lock(lock_);
  if (!load_so()) {
    Errorf("load north so failed");
    unload_so();
    return false;
  }
  if (!start_app()) {
    Errorf("start north app failed");
    stop_app();
    unload_so();
    return false;
  }
  Infof("north start success");
  return true;
}

bool NorthApp::Stop() {
  std::lock_guard<std::mutex> lock(lock_);
  stop_app();
  Warnf("north app stopped");
  return unload_so();
}

bool NorthApp::PublishData(const xbrother::publisher::IBoardInfo *board,
            const std::vector <std::shared_ptr<xbrother::publisher::ISpotInfo>> &spots) {
  if (!flag_) {
    return true;
  }
  if (north_ == nullptr) {
    return false;
  }
  north_->UpdateValue(board->GetResource(), std::to_string(board->GetStatus()));
  for (auto &item :spots) {
    north_->UpdateValue(item->GetResource(), item->GetValue());
  }
  return true;
}

bool NorthApp::load_so() {
  if (handle_) {
    return true;
  }
  handle_ = dlopen(so_path_.c_str(), RTLD_LAZY);
  if (!handle_) {
    Errorf("Load north plugin(%s) failed: %s", so_path_.c_str(), dlerror());
    return false;
  }
  func_handle_ = (NORTH_CREATE_FUNC) dlsym(handle_, "CreateNorth");
  if (!func_handle_) {
    Errorf("Load north plugin(%s) find func(CreateNorth) failed: %s", so_path_.c_str(), dlerror());
    return false;
  }

  auto ver_func = (NORTH_VER_FUNC) dlsym(handle_, "GetVer");
  if (!ver_func) {
    Errorf("Load north plugin(%s) find func(GetVer) failed: %s", so_path_.c_str(), dlerror());
    return false;
  }
  Infof("Load north plugin(%s) success(%s)", so_path_.c_str(), ver_func().c_str());
  return true;
}

bool NorthApp::unload_so() {
  if (north_ != nullptr) {
    stop_app();
  }
  func_handle_ = nullptr;
  if (!handle_) {
    return true;
  }
  dlclose(handle_);
  handle_ = nullptr;
  Warnf("north so unload");
  return true;
}

bool NorthApp::start_app() {
  if (func_handle_ == nullptr) {
    return false;
  }
  if (north_) {
    stop_app();
  }
  north_ = func_handle_();
  if (north_ == nullptr) {
    Errorf("creat north app failed");
    return false;
  }
  if (!north_->Init(north_params_,  std::shared_ptr<IUpdateValue>(this))) {
    Errorf("north app init failed");
    return false;
  }
  return north_->Start();
}

bool NorthApp::stop_app() {
  if (north_ == nullptr) {
    return true;
  }
  north_->Stop();
  delete north_;
  north_ = nullptr;
  Infof("north app stopped");
  return true;
}

bool NorthApp::read_config() {
  try {
    Poco::JSON::Parser parser;
    Poco::FileInputStream f(config_path_);
    parser.parse(f);
    if (parser.result().type() != typeid(Poco::JSON::Object::Ptr)) {
      Errorf("read north config file failed: %s", config_path_.c_str());
      return false;
    }
    Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
    if (obj->size() == 0) {
      Errorf("read north config file failed: %s", config_path_.c_str());
      return false;
    }
    for (auto &g: obj->getNames()) {
      north_params_[g] = obj->get(g).convert<std::string>();
    }
  } catch (...) {
    Errorf("read north config file failed: %s", config_path_.c_str());
    return false;
  }
  if (north_params_.find("so_name") == north_params_.end()) {
    Errorf("north config not find key(so_name)");
    return false;
  }
  so_path_ += "/" + north_params_["so_name"];
  return true;
}

std::string NorthApp::GetName() {
  return NORTH_APP_NAME;
}

std::string NorthApp::GetVersion() {
  return "0.0.1";
}

bool NorthApp::Update(const std::string &resource_id, const std::string &value) {
  Poco::JSON::Object json_data, json_res;
  std::string error_msg;
  json_data.set("resource_id", resource_id);
  json_data.set("value", value);
  int ret = context_->CallApi(CollectAppUri::ControlUri, json_data, json_res, error_msg);
  return (ret == SUCCESS_X);
}

} //namespace xboard
} //namespace xbrother