//
// Created by zhangyongchang on 2020/3/4.
//

#ifndef XBOARD_STRATEGY_INFO_H
#define XBOARD_STRATEGY_INFO_H

#include <functional>
#include <string>
#include <memory>
#include <vector>
#include <unordered_map>

namespace xbrother {
namespace strategy {

typedef std::function<int(const std::string &, const std::string &)> ActionCallBack;

struct StrategyConditionDB {
  std::string type;
  std::string key;
  std::string compare_operator;
  std::string value;
  std::string rel_operator;
};

struct StrategyActionDB {
  std::string type;
  std::string key;
  std::string run_operator;
  std::string value;
};

struct StrategyGroupDB {
  std::vector<std::shared_ptr<StrategyConditionDB>> conditions;
  std::string rel_operator;
};

struct StrategyInfoDB {
  bool enable;
  int run_status;
  int64_t create_timestamp;
  int64_t run_timestamp;
  std::string name;
  std::string error_msg;
  std::shared_ptr<StrategyActionDB> action;
  std::vector<std::shared_ptr<StrategyGroupDB>> groups;

  StrategyInfoDB() : enable(false),
                     run_status(0),
                     create_timestamp(0),
                     run_timestamp(0),
                     action(nullptr) {

  }
};

class IStrategyStore {
  public:
    IStrategyStore() {};

    virtual ~IStrategyStore() {};

    virtual bool Init(const std::unordered_map<std::string, std::string> &params) = 0;

    virtual bool Add(std::shared_ptr<StrategyInfoDB> info, std::string &error) = 0;

    virtual bool Update(const std::string &name, std::shared_ptr<StrategyInfoDB> info, std::string &error) = 0;

    virtual bool Delete(const std::string &name, std::string &error) = 0;

    virtual bool GetAll(std::vector<std::shared_ptr<StrategyInfoDB>> &info_list, std::string &error) = 0;

    virtual std::shared_ptr<StrategyInfoDB> GetByName(const std::string &name, std::string &error) = 0;

    virtual void Store()=0;
};

class IStrategyAction {
  public:
    virtual ~IStrategyAction(){};

    virtual bool Do()=0;
};

} //strategy
} //xbrother

#endif //XBOARD_STRATEGY_INFO_H
