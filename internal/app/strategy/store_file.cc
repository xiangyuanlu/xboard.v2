//
// Created by zhangyongchang on 2020/3/4.
//

#include <sstream>
#include <fstream>

#include "Poco/FileStream.h"

#include "lib/log/log.h"

#include "store_file.h"

namespace xbrother {
namespace strategy {
StoreFile::StoreFile() {
  list_.reserve(MAX_STRATEGY_COUNT);
}

StoreFile::~StoreFile() {
  Store();
}

bool StoreFile::Init(const std::unordered_map<std::string, std::string> &params) {
  auto path = params.find("path");
  if (path == params.end()) {
    return false;
  }

  file_path_ = path->second;

  load();

  return true;
}

bool StoreFile::Add(std::shared_ptr<StrategyInfoDB> info, std::string &error) {
  std::lock_guard<std::mutex> lock(lock_);
  if (list_.size() > MAX_STRATEGY_COUNT) {
    error = "策略已达到上限，无法继续添加";
    return false;
  }
  if (info == nullptr) {
    return false;
  }
  for (auto &item:list_) {
    if (item->name == info->name) {
      error = "策略已存在";
      return false;
    }
  }
  list_.push_back(info);

  return store(error);
}

bool StoreFile::Update(const std::string &name, std::shared_ptr<StrategyInfoDB> info, std::string &error) {
  if (list_.empty()) {
    error = "策略不存在";
    return false;
  }
  int index = 0;
  std::lock_guard<std::mutex> lock(lock_);
  for (auto &item:list_) {
    if (item->name == name) {
      break;
    }
    index++;
  }
  if (index >= list_.size()) {
    error = "策略不存在";
    return false;
  }
  list_[index] = info;

  return store(error);
}

bool StoreFile::Delete(const std::string &name, std::string &error) {
  std::lock_guard<std::mutex> lock(lock_);
  for (auto item = list_.begin(); item != list_.end(); ++item) {
    if ((*item)->name == name) {
      list_.erase(item);
      return store(error);
    }
  }
  error = "策略不存在";
  return false;

}

bool StoreFile::GetAll(std::vector<std::shared_ptr<StrategyInfoDB>> &info_list, std::string &error) {
  std::lock_guard<std::mutex> lock(lock_);
  info_list.assign(list_.begin(), list_.end());
  return true;
}

std::shared_ptr<StrategyInfoDB> StoreFile::GetByName(const std::string &name, std::string &error) {
  std::lock_guard<std::mutex> lock(lock_);
  for (auto &item:list_) {
    if (item->name == name) {
      return item;
    }
  }
  error = "不存在";
  return nullptr;
}

void StoreFile::Store() {
  std::string err;
  std::lock_guard<std::mutex> lock(lock_);
  store(err);
}

bool StoreFile::store(std::string &error) {
//  std::string content;
  int size = list_.size() / 5 * 4096;
  if (list_.size() % 5 != 0) {
    size += 4096;
  }
  std::stringstream content;
  content.str().reserve(size);
  content << "{\n  \"strategy\": [\n";
  bool main_first = true;
  for (auto &item : list_) {
    if (main_first) {
      content << "    {\n";
      main_first = false;
    } else {
      content << "    ,{\n";
    }
    content << "      \"name\": \"" << item->name << "\",\n";
    content << "      \"create_timestamp\": " << item->create_timestamp << ",\n";
    content << "      \"run_timestamp\": " << item->run_timestamp << ",\n";
    content << "      \"run_status\": " << item->run_status << ",\n";
    content << "      \"error_msg\": \"" << item->error_msg << "\",\n";
    content << "      \"enable\": " << item->enable << ",\n";
    //group
    content << "      \"groups\": [\n";
    bool g_first = true;
    for (auto &g:item->groups) {
      if (g_first) {
        content << "        {\n       \"conditions\": [\n";
        g_first = false;
      } else {
        content << "        ,{\n       \"conditions\": [\n";
      }
      bool c_first = true;
      for (auto &c:g->conditions) {
        if (c_first) {
          content<<"            {\n";
          c_first = false;
        } else {
          content<<"            ,{\n";
        }
        content<<"              \"type\": \""<<c->type<<"\",\n";
        content<<"              \"key\": \""<<c->key<<"\",\n";
        content<<"              \"operator\": \""<<c->compare_operator<<"\",\n";
        content<<"              \"value\": \""<<c->value<<"\",\n";
        content<<"              \"rel_operator\": \""<<c->rel_operator<<"\"\n";
        content<<"            }\n";
      }
      content << "          ],\n";
      content << "          \"operator\": \"" << g->rel_operator << "\"\n";
      content << "        }\n";
    }
    content << "      ],\n      \"action\": {\n";
    content << "        \"type\": \"" << item->action->type << "\",\n";
    content << "        \"key\": \"" << item->action->key << "\",\n";
    content << "        \"operator\": \"" << item->action->run_operator << "\",\n";
    content << "        \"value\": \"" << item->action->value << "\"\n";
    content << "      }\n    }\n";
  }
  content << "  ]\n}";
  std::fstream out(file_path_, std::ios::out | std::ios::binary);
  if (!out.is_open()) {
    error = "写入文件失败";
    return false;
  }
  out.write(content.str().c_str(), content.str().size());
  out.close();
  return true;
}

void StoreFile::load() {
  Errorf("load %s ", file_path_.c_str());
  try {
    Poco::FileInputStream f(file_path_);
    Poco::JSON::Parser parser;
    parser.parse(f);
    if (parser.result().type() != typeid(Poco::JSON::Object::Ptr)) {
      return;
    }

    Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
    if (obj->size() == 0 || obj->get("strategy").isEmpty()) {
      Errorf("load ");
      return;
    }
    auto var_list = obj->get("strategy");
    if (!var_list.isArray()) {
      Errorf("load ");
      return;
    }
    auto strategy_list = var_list.extract<Poco::JSON::Array::Ptr>();
    for (int i = 0; i < strategy_list->size(); ++i) {
      auto new_obj = strategy_list->getObject(i);
      if (new_obj.isNull()) {
        Errorf("load 222");
        continue;
      }
      auto new_strategy = std::make_shared<StrategyInfoDB>();
      if (new_obj->get("name").isEmpty()) {
        Errorf("load 333");
        continue;
      }
      new_strategy->name = new_obj->get("name").toString();
      new_strategy->create_timestamp = atoll(new_obj->get("create_timestamp").toString().c_str());
      new_strategy->run_timestamp = atoll(new_obj->get("run_timestamp").toString().c_str());
      new_strategy->run_status = atoi(new_obj->get("run_status").toString().c_str());
      new_strategy->error_msg = new_obj->get("error_msg").toString();
      new_strategy->enable = new_obj->get("enable").toString() == "1";
      if (!new_obj->get("action").isEmpty() && new_obj->isObject("action")) {
        auto action_obj = new_obj->getObject("action");
        auto new_action = std::make_shared<StrategyActionDB>();
        new_action->type = action_obj->get("type").toString();
        new_action->key = action_obj->get("key").toString();
        new_action->run_operator = action_obj->get("operator").toString();
        new_action->value = action_obj->get("value").toString();
        new_strategy->action = new_action;
      }
      list_.push_back(new_strategy);
      if (!new_obj->get("groups").isArray() || new_obj->get("groups").isEmpty() || new_obj->get("groups").size() > 2) {
        continue;
      }
      auto group_array = new_obj->getArray("groups");
      for (int j = 0; j < group_array->size(); ++j) {
        auto group_obj = group_array->getObject(j);
        if (group_obj.isNull()) {
          continue;
        }
        auto new_group = make_group(*group_obj);

        if (new_group == nullptr) {
          continue;
        }
        new_strategy->groups.push_back(new_group);
      }
    }
  } catch (...) {
    Warnf("load strategy failed:%s", file_path_.c_str());
    return;
  }
}

std::shared_ptr<StrategyGroupDB> StoreFile::make_group(const Poco::JSON::Object &g) {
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


} //strategy
} //xbrother