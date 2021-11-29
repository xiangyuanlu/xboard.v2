//
// Created by zhangyongchang on 2020/3/4.
//

#include "strategy_manager.h"

#include <time.h>

#include "Poco/UTF8String.h"

#include "lib/types/error_code.h"
#include "lib/log/log.h"
#include "lib/util/byte_to_hex.h"

namespace xbrother {
namespace strategy {

StrategyManager::StrategyManager() :
  store_(std::make_shared<StoreFile>()),
  scheduler_(nullptr) {

}

StrategyManager::~StrategyManager() {

}

bool StrategyManager::Init(xbrother::util::Config &cfg,const std::shared_ptr<StrategyScheduler> &scheduler) {
  std::unordered_map<std::string, std::string> params;
  scheduler_ = scheduler;
  cfg.GetModule("store", params);
  if (!store_->Init(params)) {
    Errorf("init store failed");
    return false;
  }
  std::vector<std::shared_ptr<StrategyInfoDB>> info_list;
  std::string err_msg;
  store_->GetAll(info_list, err_msg);
  for (auto &item:info_list) {
    scheduler_->AddStrategy(item);
  }

  return true;
}

int StrategyManager::List(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
                          std::string &err_msg) {
  std::vector<Poco::JSON::Object> list_obj;
  std::vector<std::shared_ptr<StrategyInfoDB>> info_list;
  if (args.find("number") == args.end() || args.find("size") == args.end()) {
    return PARAMS_ERROR;
  }
  int number = atoi(args.at("number").c_str());
  int size = atoi(args.at("size").c_str());
  if (number <= 0 || size <= 0) {
    return PARAMS_ERROR;
  }
  int start_index = (number - 1) * size + 1;
  int count = 0;
  if (start_index <= 20 ) {
    if (!store_->GetAll(info_list, err_msg)) {
      return UNKNOW_ERROR;
    }
  }
  int curr_index = 1;
  for (auto &item: info_list) {
    if (curr_index < start_index) {
      ++curr_index;
      continue;
    }
    Poco::JSON::Object tmp;
    tmp.set("id", curr_index++);
    tmp.set("name", item->name);
    tmp.set("create_timestamp", item->create_timestamp);
    tmp.set("run_timestamp", item->run_timestamp);
    tmp.set("run_status", item->run_status);
    tmp.set("error_msg", item->error_msg);
    tmp.set("enable", item->enable);
    list_obj.push_back(std::move(tmp));
    ++count;
    if (count >= size) {
      break;
    }
  }
  resp_json.set("strategy", list_obj);
  Poco::JSON::Object page;
  page.set("number", args.at("number"));
  page.set("size", args.at("size"));
  page.set("total", info_list.size());
  resp_json.set("page", page);
  return SUCCESS_X;
}

int StrategyManager::GetByName(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
                               std::string &err_msg) {
  auto itr = args.find("name");
  if (itr == args.end()) {
    return PARAMS_ERROR;
  }
  std::string name;
  char c, c1, c2;
  for (unsigned  int i = 0;i<itr->second.size(); ++i) {
    c = itr->second.at(i);
    if (c =='%') {
      c1 = itr->second[++i];
      c2 = itr->second[++i];
      c = xbrother::util::HexCharToChar(c1, c2);
    } else if ( c == '+') {
      //fix bug 36550
      c = ' ';
    }
    name.push_back(c);
  }
  name = Poco::UTF8::escape(name);
  std::vector<std::shared_ptr<StrategyInfoDB>> info_list;
  if (!store_->GetAll(info_list, err_msg)) {
    return UNKNOW_ERROR;
  }
  std::shared_ptr<StrategyInfoDB> info = nullptr;
  for (auto &item:info_list) {
    if (Poco::UTF8::escape(item->name) == name) {
      info = item;
      break;
    }
  }
  if (info == nullptr) {
    return NOT_EXIST_ERROR;
  }
  resp_json.set("name", info->name);
  std::vector<Poco::JSON::Object> group_list;
  std::vector<Poco::JSON::Object> con_list;
  con_list.reserve(3);
  for (auto &g: info->groups) {
    Poco::JSON::Object g_obj;
    con_list.clear();
    for (auto &c:g->conditions) {
      Poco::JSON::Object c_obj;
      c_obj.set("type", c->type);
      c_obj.set("key", c->key);
      c_obj.set("operator", c->compare_operator);
      c_obj.set("value", c->value);
      c_obj.set("rel_operator", c->rel_operator);
      con_list.push_back(std::move(c_obj));
    }
    g_obj.set("conditions", con_list);
    g_obj.set("operator", g->rel_operator);
    group_list.push_back(g_obj);
  }
  resp_json.set("groups", group_list);
  Poco::JSON::Object action_obj;
  action_obj.set("type", info->action->type);
  action_obj.set("key", info->action->key);
  action_obj.set("operator", info->action->run_operator);
  action_obj.set("value", info->action->value);
  resp_json.set("action", action_obj);

  return SUCCESS_X;
}

int StrategyManager::Add(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
  int ret = UNKNOW_ERROR;
  try {
    if (req_json.get("name").isEmpty()) {
      return PARAMS_ERROR;
    }
    auto new_info = std::make_shared<StrategyInfoDB>();
    new_info->name = req_json.get("name").toString();
    new_info->create_timestamp = std::time(nullptr);
    new_info->enable = true;
    new_info->run_status = 0;
    new_info->run_timestamp = 0;
    new_info->action = make_action(req_json);
    auto group_array = req_json.getArray("groups");
    for (int j = 0; j < group_array->size(); ++j) {
      auto group_obj = group_array->getObject(j);
      if (group_obj.isNull()) {
        continue;
      }
      auto new_group = make_group(*group_obj);
      if (new_group == nullptr) {
        continue;
      }
      new_info->groups.push_back(new_group);
    }
    if (store_->Add(new_info, err_msg)) {
      scheduler_->AddStrategy(new_info);
      ret = SUCCESS_X;
    }
  } catch (...) {

  }
  return ret;
}

int StrategyManager::Update(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
  int ret = UNKNOW_ERROR;
  try {
    if (req_json.get("name").isEmpty() || req_json.get("last_name").isEmpty()) {
      return PARAMS_ERROR;
    }
    auto old_info = store_->GetByName(req_json.get("last_name").toString(), err_msg);
    if (old_info == nullptr) {
      return NOT_EXIST_ERROR;
    }

    //fix bug 36556
    if (req_json.get("last_name").toString() !=  req_json.get("name").toString()) {
      auto new_info = store_->GetByName(req_json.get("name").toString(), err_msg);
      if (new_info != nullptr) {
        return IS_EXIST_ERROR;
      }
    }
    auto new_info = std::make_shared<StrategyInfoDB>();
    new_info->name = req_json.get("name").toString();
    new_info->create_timestamp = old_info->create_timestamp;
    new_info->enable = old_info->enable;
    new_info->run_status = old_info->run_status;
    new_info->run_timestamp = old_info->run_timestamp;
    new_info->error_msg = old_info->error_msg;
    new_info->action = make_action(req_json);
    auto group_array = req_json.getArray("groups");
    for (int j = 0; j < group_array->size(); ++j) {
      auto group_obj = group_array->getObject(j);
      if (group_obj.isNull()) {
        continue;
      }
      auto new_group = make_group(*group_obj);
      if (new_group == nullptr) {
        continue;
      }
      new_info->groups.push_back(new_group);
    }
    if (store_->Update(req_json.get("last_name").toString(), new_info, err_msg)) {
      scheduler_->RemoveStrategy(req_json.get("last_name").toString());
      scheduler_->AddStrategy(new_info);
      ret = SUCCESS_X;
    }
  } catch (...) {

  }
  return ret;
}

int StrategyManager::Delete(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
  int ret = UNKNOW_ERROR;
  try {
    if (req_json.get("names").isEmpty() || !req_json.get("names").isArray()) {
      return PARAMS_ERROR;
    }
    auto arr = req_json.getArray("names");
    for (int i = 0; i < arr->size(); ++i) {
      auto name = arr->get(i).toString();
      store_->Delete(name, err_msg);
      scheduler_->RemoveStrategy(name);
    }
    ret = SUCCESS_X;
  } catch (...) {

  }
  return ret;
}

int StrategyManager::Enable(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
  int ret = UNKNOW_ERROR;
  try {
    if (req_json.get("name").isEmpty() || req_json.get("enable").isEmpty()) {
      return PARAMS_ERROR;
    }
    auto info = store_->GetByName(req_json.get("name").toString(), err_msg);
    if (info == nullptr) {
      return NOT_EXIST_ERROR;
    }
    info->enable = req_json.get("enable").toString() == "true";

    ret = SUCCESS_X;
    //fix bug 36551
    store_->Store();
  } catch (...) {

  }
  return ret;
}

int StrategyManager::RunOnce(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
  int ret = UNKNOW_ERROR;
  try {
    if (req_json.get("name").isEmpty()) {
      return PARAMS_ERROR;
    }
    auto info = store_->GetByName(req_json.get("name").toString(), err_msg);
    if (info == nullptr) {
      return NOT_EXIST_ERROR;
    }
    scheduler_->DoStrategy(info->name);
    ret = SUCCESS_X;
  } catch (...) {

  }
  return ret;
}

void StrategyManager::UpdateRunTime() {
  store_->Store();
}

std::shared_ptr<StrategyGroupDB> StrategyManager::make_group(const Poco::JSON::Object &g) {
  if (g.get("conditions").isEmpty() || !g.get("conditions").isArray()) {
    return nullptr;
  }

  auto new_group = std::make_shared<StrategyGroupDB>();
  new_group->rel_operator = g.get("operator").toString();
  auto con_arr = g.getArray("conditions");
  for (int i = 0; i < con_arr->size(); ++i) {
    auto con_obj = con_arr->getObject(i);
    if (con_obj.isNull()) {
      continue;
    }
    auto new_con = std::make_shared<StrategyConditionDB>();
    new_con->type = con_obj->get("type").toString();
    new_con->key = con_obj->get("key").toString();
    new_con->compare_operator = con_obj->get("operator").toString();
    new_con->value = con_obj->get("value").toString();
    new_con->rel_operator = con_obj->get("rel_operator").toString();
    new_group->conditions.push_back(new_con);
  }
  return new_group;
}

std::shared_ptr<StrategyActionDB> StrategyManager::make_action(const Poco::JSON::Object &g) {
  if (!g.get("action").isEmpty() && g.isObject("action")) {
    auto action_obj = g.getObject("action");
    auto new_action = std::make_shared<StrategyActionDB>();
    new_action->type = action_obj->get("type").toString();
    new_action->key = action_obj->get("key").toString();
    new_action->run_operator = action_obj->get("operator").toString();
    new_action->value = action_obj->get("value").toString();
    return new_action;
  }
  return nullptr;
}

} //strategy
} //xbrother