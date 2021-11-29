//
// Created by zhangyongchang on 2020/3/3.
//
#include "strategy_app.h"

#include <functional>

#include "lib/types/app_uri.h"

#include "strategy_manager.h"

namespace xbrother {
namespace strategy {
StrategyApp::StrategyApp() :
  scheduler_(nullptr),
  context_(nullptr) {

}

StrategyApp::~StrategyApp() {
  Stop();
}

bool StrategyApp::Init(const std::shared_ptr<IAppContext> &context) {
  context_ = context;
  if (context_ == nullptr) {
    return false;
  }
  //加载配置
  xbrother::util::Config cfg;
  std::unordered_map<std::string, std::string> params;
  context_->GetConfig("strategy", params);
  cfg.Init(params["conf"]);

  //初始化调度
  scheduler_ = std::make_shared<StrategyScheduler>();
  scheduler_->Init(std::bind(&StrategyApp::Control, this, std::placeholders::_1, std::placeholders::_2));

  //初始化管理
  StrategyManager::getInstance().Init(cfg, scheduler_);

  //注册
  if (params.find("flag") == params.end()) {
    context_->RegisterDataSubscriber("strategy", scheduler_);
  }

  return registry_api();
}

bool StrategyApp::Start() {
  scheduler_->Start();
  return true;
}

bool StrategyApp::Stop() {
  scheduler_->Stop();
  return true;
}

std::string StrategyApp::GetName() {
  return "strategy";
}

std::string StrategyApp::GetVersion() {
  return "0.0.1";
}

int StrategyApp::Control(const std::string &resource_id, const std::string &value) {
  Poco::JSON::Object res_json, resp_json;
  std::string err_msg;

  res_json.set("resource_id", resource_id);
  res_json.set("value", value);

  return context_->CallApi(CollectAppUri::ControlUri, res_json, resp_json, err_msg);
}

bool StrategyApp::registry_api() {
  context_->RegisterApi("/strategy/list",
                        std::bind(&StrategyManager::List, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  context_->RegisterApi("/strategy/info",
                        std::bind(&StrategyManager::GetByName, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  context_->RegisterApi("/strategy/add",
                        std::bind(&StrategyManager::Add, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  context_->RegisterApi("/strategy/update",
                        std::bind(&StrategyManager::Update, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  context_->RegisterApi("/strategy/delete",
                        std::bind(&StrategyManager::Delete, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  context_->RegisterApi("/strategy/enable",
                        std::bind(&StrategyManager::Enable, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  context_->RegisterApi("/strategy/run",
                        std::bind(&StrategyManager::RunOnce, StrategyManager::getInstance(), std::placeholders::_1,
                                  std::placeholders::_2, std::placeholders::_3));

  return true;
}

} //strategy
} //xbrother