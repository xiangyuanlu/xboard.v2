//
// Created by zhangyongchang on 2020/3/3.
//

#ifndef XBOARD_STRATEGY_APP_H
#define XBOARD_STRATEGY_APP_H

#include "lib/types/app.h"

#include "strategy_scheduler.h"

namespace xbrother {
namespace strategy {
class StrategyApp:public IApp {
  public:
    StrategyApp();

    ~StrategyApp() override;

    bool Init(const std::shared_ptr<IAppContext> &context) override;

    bool Start() override;

    bool Stop() override;

    std::string GetName() override;

    std::string GetVersion() override;

    int Control(const std::string &resource_id, const std::string &value);

  private:
    std::shared_ptr<IAppContext> context_;
    std::shared_ptr<StrategyScheduler> scheduler_;

    bool registry_api();
};
} //strategy
} //xbrother

#endif //XBOARD_STRATEGY_APP_H
