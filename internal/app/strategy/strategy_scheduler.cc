//
// Created by zhangyongchang on 2020/3/5.
//

#include <time.h>

#include "lib/util/x_split.h"
#include "lib/types/error_code.h"

#include "strategy_scheduler.h"

namespace xbrother {
namespace strategy {

StrategyCondition::StrategyCondition() :
  is_and_(false),
  is_resource_(false),
  is_equal_(false),
  judge_flag_(false),
  first_flag_(true),
  exp_value_(0) {

}

bool StrategyCondition::Init(const std::shared_ptr<StrategyConditionDB> &info) {
  if (info == nullptr) {
    return false;
  }
  info_ = info;
  is_and_ = info_->rel_operator == "&&";
  is_resource_ = info_->type == "value";
  //时间，更新exp_value_
  if (!is_resource_) {
    std::vector<std::string> hms;
    exp_value_ = 0;
    xbrother::util::SplitString(info_->value, ':', false, hms);
    if (hms.size() > 3) {
      return false;
    }
    if (!hms.empty()) {
      exp_value_ += atoi(hms[0].c_str()) * 3600;
    }
    if (hms.size() > 1) {
      exp_value_ += atoi(hms[1].c_str()) * 60;
    }
    if (hms.size() > 2) {
      exp_value_ += atoi(hms[2].c_str());
    }
  }
  //判断
  if (info_->compare_operator == "!=") {
    op_ = JUDGE_NOT_EQUAL;
  } else if (info_->compare_operator == ">") {
    op_ = JUDGE_GREATER;
  } else if (info_->compare_operator == ">=") {
    op_ = JUDGE_GREATER_THAN;
  } else if (info_->compare_operator == "<") {
    op_ = JUDGE_LESS;
  } else if (info_->compare_operator == "<=") {
    op_ = JUDGE_LESS_THAN;
  } else {
    op_ = JUDGE_EQUAL;
    is_equal_ = true;
  }

  return true;
}

bool StrategyCondition::Judge(int hms) {
  if (is_resource_) {
    //值判断
    return compare(last_value_, info_->value, op_);
  } else {
    // fix bug 36524
    if (is_equal_) {
      if ( hms < exp_value_) {
        judge_flag_ = false;
        first_flag_ = false;
        return false;
      } if (hms == exp_value_) {
        //启动后刚好
        first_flag_ = false;
        judge_flag_ = true;
        return true;
      } else {
        if (first_flag_) {
          //启动后条件已过
          first_flag_ = false;
          judge_flag_ = true;
          return false;
        }
        if (judge_flag_) {
          return false;
        } else {
          judge_flag_ = true;
          return true;
        }
      }
    }
    return compare(hms, exp_value_, op_);
  }
}

StrategyGroup::StrategyGroup() :
  child_has_and_(false),
  child_has_time_(false),
  child_has_resource_(false),
  is_and_(false),
  info_(nullptr) {

}

bool StrategyGroup::Init(const std::shared_ptr<StrategyGroupDB> &info) {
  if (info == nullptr) {
    return false;
  }
  info_ = info;
  is_and_ = info_->rel_operator == "&&";
  condition_list_.reserve(info_->conditions.size());
  for (auto &c:info_->conditions) {
    auto new_c = std::make_shared<StrategyCondition>();
    if (!new_c->Init(c)) {
      return false;
    }
    if (new_c->is_resource_) {
      child_has_resource_ = true;
    } else {
      child_has_time_ = true;
    }
    if (new_c->is_and_) {
      child_has_and_ = true;
    }
    condition_list_.push_back(new_c);
  }
  return true;
}

bool StrategyGroup::Judge(int hms) {
  bool result = true;
  for (auto &c:condition_list_) {
    result = c->Judge(hms);
    if (result) {
      if (!child_has_and_) {
        break;
      }
    } else {
      if (c->is_and_) {
        break;
      }
    }
  }
  return result;
}

StrategyInfo::StrategyInfo() :
  has_and_(false),
  only_resource_(false),
  run_flag_(false),
  init_flag(false),
  day_first_do_success_(false),
  value_abnormal_(false),
  last_timestamp_(0) {

}

StrategyInfo::~StrategyInfo() {

}

bool StrategyInfo::Init(const std::shared_ptr<StrategyInfoDB> &info, const ActionCallBack &cb) {
  if (info == nullptr) {
    return false;
  }
  cb_ = cb;
  info_ = info;
  if (info_->groups.size() < 1) {
    info_->run_status = RUN_STATUS_INIT;
    info_->error_msg = "init error: group empty";
    return false;
  }
  has_and_ = false;
  only_resource_ = true;
  run_flag_ = false;
  group_list_.reserve(info_->groups.size());
  for (auto &g:info_->groups) {
    auto new_group = std::make_shared<StrategyGroup>();
    if (!new_group->Init(g)) {
      info_->run_status = RUN_STATUS_INIT;
      info_->error_msg = "init error: group init failed";
      return false;
    }
    group_list_.push_back(new_group);
    if (new_group->is_and_) {
      has_and_ = true;
    }
    if (new_group->child_has_time_) {
      only_resource_ = false;
    }
    for (auto &c:new_group->condition_list_) {
      if (c->is_resource_) {
        resource_condition_[c->info_->key].push_back(c);
      }
    }
  }
  init_flag = true;
  return true;
}

bool StrategyInfo::TryDo(int hms) {
  if (!info_->enable) {
    return false;
  }
  if (info_->run_status == RUN_STATUS_INIT) {
    return false;
  }
  if (value_abnormal_) {
    if (info_->run_status != RUN_STATUS_VALUE) {
      info_->run_timestamp = time(nullptr);
      info_->run_status = RUN_STATUS_VALUE;
      info_->error_msg = "run error:resource(spot) has abnormal value(stop collect or collect error or deleted)";
      return false;
    }
  } else {
    if (info_->run_status == RUN_STATUS_VALUE) {
      info_->run_timestamp = time(nullptr);
      info_->run_status = RUN_STATUS_OK;
      info_->error_msg.clear();
      return false;
    }
  }
  if (only_resource_ && !run_flag_) {
    //数据未更新
    return false;
  }
  if (!only_resource_) {
    //时间变更 或者跨天, 需要继续执行
    if (hms <= last_timestamp_) {
      day_first_do_success_ = false;
    }
    if (day_first_do_success_ && !run_flag_ && (hms > last_timestamp_) && (hms - last_timestamp_) < 5) {
      //已执行成功，每5秒执行一次
      return false;
    }
  }

  info_->run_timestamp = time(nullptr);
  last_timestamp_ = hms;
  if (info_->action == nullptr) {
    info_->run_status = RUN_STATUS_ACTION;
    info_->error_msg = "run error:action is empty";
    return false;
  }
  //判断
  bool do_flag = false;
  for (auto &c:group_list_) {
    do_flag = c->Judge(hms);
    if (do_flag) {
      if (!has_and_) {
        break;
      }
    } else {
      if (c->is_and_) {
        break;
      }
    }
  }
  if (do_flag) {
    int ret = cb_(info_->action->key, info_->action->value);
    if (ret != SUCCESS_X) {
      info_->run_status = RUN_STATUS_DO;
      info_->error_msg = "run error: code " + std::to_string(ret);
    } else {
      info_->run_status = RUN_STATUS_OK;
      info_->error_msg = "";
      day_first_do_success_ = true;
      update_run_flag(false);
    }
  }

  return true;
}

void StrategyInfo::UpdateValue(const std::string &resource_id, const std::string &value, uint8_t resource_status) {
  auto c = resource_condition_.find(resource_id);
  if (c == resource_condition_.end()) {
    return;
  }
  if (resource_status != 1) {
    value_abnormal_ = true;
    return ;
  }
  value_abnormal_ = false;
  bool update_flag = false;
  for (auto &item:c->second) {
    if (item->last_value_ == value) {
      continue;
    } else {
      update_flag = true;
      item->last_value_ = value;
    }
  }

  if (update_flag) {
    update_run_flag(true);
  }
}

bool StrategyInfo::Do() {
  int ret = cb_(info_->action->key, info_->action->value);
  info_->run_timestamp = time(nullptr);
  if (ret != SUCCESS_X) {
    info_->run_status = RUN_STATUS_DO;
    info_->error_msg = "run error: code " + std::to_string(ret);
  } else {
    info_->run_status = 0;
    info_->error_msg = "";
  }
  return true;
}

void StrategyInfo::update_run_flag(bool flag) {
  std::lock_guard<std::mutex> lock(lock_);
  run_flag_ = flag;
}

StrategyScheduler::StrategyScheduler() :
  flag_(false),
  zone_pos_(28800) {

}

StrategyScheduler::~StrategyScheduler() {
  Stop();
}

bool StrategyScheduler::Init(const ActionCallBack &cb) {
  value_cb_ = cb;
  return true;
}

void StrategyScheduler::AddStrategy(const std::shared_ptr<StrategyInfoDB> &info) {
  remove(info->name);
  auto new_strategy = std::make_shared<StrategyInfo>();
  new_strategy->Init(info, value_cb_);
  add(new_strategy);
}

void StrategyScheduler::RemoveStrategy(const std::string &name) {
  remove(name);
}

bool StrategyScheduler::PublishData(const publisher::IBoardInfo *board,
                                    const std::vector<std::shared_ptr<publisher::ISpotInfo>> &spots) {
  if ( device_list_.empty() || device_list_.find(board->GetResource()) == device_list_.end()) {
    return true;
  }
  std::vector<std::shared_ptr<StrategyInfo>> s_list;
  for (auto &item : spots) {
    if (resource_strategy_.find(item->GetResource()) == resource_strategy_.end()) {
      continue;
    }
    s_list.clear();
    findByResource(item->GetResource(), s_list);
    for (auto &s:s_list) {
      s->UpdateValue(item->GetResource(), item->GetValue(), item->GetStatus());
    }
  }

  return true;
}

void StrategyScheduler::Start() {
  flag_ = true;
  std::thread tm(&StrategyScheduler::run, this);
  run_thread_.swap(tm);
}

void StrategyScheduler::Stop() {
  flag_ = false;
  run_thread_.join();
}

void StrategyScheduler::run() {
  int current_hms = 0;
  std::vector<std::shared_ptr<StrategyInfo>> do_list;
  while (true) {
    if (!flag_) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    {
      std::lock_guard<std::mutex> lock(lock_);
      do_list.clear();
      do_list.assign(strategy_.begin(), strategy_.end());
    }
    current_hms = static_cast<int>(time(nullptr) + zone_pos_) % 86400;

    for (auto &s:do_list) {
      if (!flag_) {
        break;
      }
      s->TryDo(current_hms);
    }
  }
}

void StrategyScheduler::remove(const std::string &name) {
  std::lock_guard<std::mutex> lock(lock_);
  for (auto item = strategy_.begin(); item != strategy_.end(); ++item) {
    if ((*item)->info_->name != name) {
      continue;
    }
    std::vector<std::string> str_list;
    std::string device_id;
    str_list.reserve(6);
    for (auto &rc:(*item)->resource_condition_) {
      auto itr = resource_strategy_.find(rc.first);
      if (itr == resource_strategy_.end()) {
        continue;
      }
      //删除 resource_strategy_
      for (auto i=itr->second.begin(); i!=itr->second.end(); ++i) {
        if ((*i)->info_->name == name) {
          itr->second.erase(i);
          break;
        }
      }
      if (itr->second.empty()) {
        resource_strategy_.erase(itr);
      }
      //删除 device_list_
      str_list.clear();
      xbrother::util::SplitString(rc.first, '_', false, str_list);
      if (str_list.size() > 1) {
        device_id = str_list[0] + "_" + str_list[1];
        auto d_itr = device_list_.find(device_id);
        if (d_itr != device_list_.end()) {
          d_itr->second--;
          if (d_itr->second<=0) {
            device_list_.erase(d_itr);
          }
        }
      }
    }
    strategy_.erase(item);
    break;
  }
}

void StrategyScheduler::add(const std::shared_ptr<StrategyInfo> &info) {
  std::lock_guard<std::mutex> lock(lock_);
  for (auto &item:strategy_) {
    if (item->info_->name == info->info_->name) {
      return;
    }
  }
  strategy_.push_back(info);

  std::vector<std::string> str_list;
  std::string device_id;
  str_list.reserve(6);
  if (info->init_flag) {
    for (auto &item:info->resource_condition_) {
      resource_strategy_[item.first].push_back(info);
      str_list.clear();
      xbrother::util::SplitString(item.first, '_', false, str_list);
      if (str_list.size() > 1) {
        device_id = str_list[0] + "_" + str_list[1];
        //计数
        if (device_list_.find(device_id) != device_list_.end()) {
          device_list_[device_id]++;
        } else {
          device_list_[device_id] = 1;
        }
      }
    }
  }
}

void StrategyScheduler::findByResource(const std::string &id, std::vector<std::shared_ptr<StrategyInfo>> &l) {
  std::lock_guard<std::mutex> lock(lock_);
  auto s = resource_strategy_.find(id);
  if (s != resource_strategy_.end()) {
    l.assign(s->second.begin(), s->second.end());
  }
}

bool StrategyScheduler::DoStrategy(const std::string &name) {
  std::shared_ptr<StrategyInfo> s = nullptr;
  {
    std::lock_guard<std::mutex> lock(lock_);
    for (auto &item:strategy_) {
      if (item->info_->name == name) {
        s = item;
        break;
      }
    }
  }
  if (s != nullptr) {
    s->Do();
  }
  return true;
}

//std::shared_ptr<StrategyInfo> StrategyScheduler::findByName(const std::string &name) {
//  std::lock_guard<std::mutex> lock(lock_);
//  for (auto &item:strategy_) {
//    if (item->info_->name == name) {
//      return item;
//    }
//  }
//  return nullptr;
//}

} //strategy
} //xbrother
