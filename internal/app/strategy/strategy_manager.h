//
// Created by zhangyongchang on 2020/3/4.
//

#ifndef XBOARD_STRATEGY_MANAGER_H
#define XBOARD_STRATEGY_MANAGER_H

#include <lib/util/config.h>


#include "store_file.h"
#include "strategy_scheduler.h"

namespace xbrother {
namespace strategy {
class StrategyManager {
  public:
    static StrategyManager &getInstance() {
      static StrategyManager mgr;
      return mgr;
    }

    ~StrategyManager();

    bool Init(xbrother::util::Config &cfg,const std::shared_ptr<StrategyScheduler> &scheduler);

    int List(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

    int GetByName(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

    int Add(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

    int Update(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

    int Delete(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

    int Enable(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

    int RunOnce(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

    void UpdateRunTime();

  private:
    std::shared_ptr<StoreFile> store_;
    std::shared_ptr<StrategyScheduler> scheduler_;

    StrategyManager();

    std::shared_ptr<StrategyGroupDB> make_group(const Poco::JSON::Object &g);

    std::shared_ptr<StrategyActionDB> make_action(const Poco::JSON::Object &g);
};
} //strategy
} //xbrother

#endif //XBOARD_STRATEGY_MANAGER_H
