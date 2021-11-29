//
// Created by zhangyongchang on 2020/3/5.
//

#ifndef XBOARD_STRATEGY_SCHEDULER_H
#define XBOARD_STRATEGY_SCHEDULER_H

#include <unordered_map>
#include <list>
#include <thread>
#include <mutex>

#include "lib/types/publisher.h"

#include "strategy_info.h"

namespace xbrother {
namespace strategy {

#define RUN_STATUS_OK 0
#define RUN_STATUS_INIT 1
#define RUN_STATUS_ACTION 2
#define RUN_STATUS_DO 3
#define RUN_STATUS_VALUE 4

#define JUDGE_EQUAL 0
#define JUDGE_NOT_EQUAL 1
#define JUDGE_GREATER 2
#define JUDGE_GREATER_THAN 3
#define JUDGE_LESS 4
#define JUDGE_LESS_THAN 5


class StrategyCondition {
  public:
    StrategyCondition();

    bool Init(const std::shared_ptr<StrategyConditionDB> &info);

    bool Judge(int hms);

  private:
    bool is_resource_;
    bool is_and_;
    bool is_equal_;
    bool judge_flag_;
    bool first_flag_;
    unsigned char op_;
    int exp_value_;
    std::string last_value_;
    std::shared_ptr<StrategyConditionDB> info_;

    friend class StrategyGroup;

    friend class StrategyInfo;

    template<typename T>
    bool compare(T a, T b, unsigned char op) {
      switch (op) {
        case JUDGE_GREATER:
          return a > b;
        case JUDGE_GREATER_THAN:
          return a >= b;
        case JUDGE_LESS:
          return a < b;
        case JUDGE_LESS_THAN:
          return a <= b;
        case JUDGE_NOT_EQUAL:
          return a != b;
      }
      return a == b;
    }
};

class StrategyGroup {
  public:
    StrategyGroup();

    bool Init(const std::shared_ptr<StrategyGroupDB> &info);

    bool Judge(int hms);

  private:
    bool child_has_resource_;
    bool child_has_and_;
    bool child_has_time_;
    bool is_and_;
    std::shared_ptr<StrategyGroupDB> info_;
    std::vector<std::shared_ptr<StrategyCondition>> condition_list_;

    friend class StrategyInfo;
};

class StrategyInfo {
  public:
    StrategyInfo();

    ~StrategyInfo();

    bool Init(const std::shared_ptr<StrategyInfoDB> &info, const ActionCallBack &cb);

    bool TryDo(int hms);

    bool Do();

    void UpdateValue(const std::string &resource_id, const std::string &value, uint8_t resource_status);

  private:
    //多个group 包含 &&
    bool has_and_;
    //条件中仅包含测点值
    bool only_resource_;
    //是否需要执行
    bool run_flag_;
    bool init_flag;
    //执行是否成功
    bool day_first_do_success_;
    // 测点异常
    bool value_abnormal_;
    //上次执行时间
    int last_timestamp_;
    ActionCallBack cb_;
    std::mutex lock_;
    std::shared_ptr<StrategyInfoDB> info_;
    std::vector<std::shared_ptr<StrategyGroup>> group_list_;
    std::unordered_map<std::string, std::vector<std::shared_ptr<StrategyCondition>>> resource_condition_;

    friend class StrategyScheduler;

    void update_run_flag(bool flag);
};


class StrategyScheduler : public xbrother::publisher::IPublisher {
  public:
    StrategyScheduler();

    ~StrategyScheduler() override;

    bool Init(const ActionCallBack &cb);

    void AddStrategy(const std::shared_ptr<StrategyInfoDB> &info);

    void RemoveStrategy(const std::string &name);

    bool DoStrategy(const std::string &name);

    void Start();

    void Stop();

    bool PublishData(const publisher::IBoardInfo *board,
                     const std::vector<std::shared_ptr<publisher::ISpotInfo>> &spots) override;

  protected:
    void run();

  private:
    bool flag_;
    int64_t zone_pos_;
    std::mutex lock_;
    std::thread run_thread_;
    ActionCallBack value_cb_;
    std::list<std::shared_ptr<StrategyInfo>> strategy_;
    std::unordered_map<std::string, int> device_list_;
    //fix bug 36528
    std::unordered_map<std::string, std::vector<std::shared_ptr<StrategyInfo>>> resource_strategy_;

    void remove(const std::string &name);

    void add(const std::shared_ptr<StrategyInfo> &info);

    void findByResource(const std::string &id, std::vector<std::shared_ptr<StrategyInfo>> &l);

//    std::shared_ptr<StrategyInfo> findByName(const std::string &name);
};

} //strategy
} //xbrother

#endif //XBOARD_STRATEGY_SCHEDULER_H
