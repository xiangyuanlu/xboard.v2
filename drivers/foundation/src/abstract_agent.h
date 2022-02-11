#pragma once

#include <list>
#include <map>
#include <mutex>
#include <vector>

#include "IAgent.h"
#include "base/transfer.h"
#include "board.h"
#include "command_executor.h"

class SchedulerWorker;
class AbstractAgent;
/*
从Agent从获取的一个Board和Transfer,涉及到生命周期的管理
 */
class SchedContext {
 public:
  SchedContext(AbstractAgent& agent);
  ~SchedContext();

  std::shared_ptr<Board> GetBoard();
  std::shared_ptr<xbrother::transfer::ITransfer> GetTransfer();

 private:
  AbstractAgent& agent_;
  std::weak_ptr<std::list<std::shared_ptr<xbrother::transfer::ITransfer>>>
      transferLists_;
  std::weak_ptr<std::list<std::shared_ptr<Board>>> boardLists_;
  std::weak_ptr<xbrother::transfer::ITransfer> transfer_;
  std::weak_ptr<Board> board_;
};

class AbstractAgent : public IAgent {
  friend class SchedContext;
  friend class SchedulerWorker;

 public:
  AbstractAgent(const std::string& params);

 public:
  int Start() override;                                 //启停采集线程
  int Stop() override;                                  //停止采集
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int UpdateBoard(std::shared_ptr<Board> board) override;
  int Match(std::string params) override;

  std::shared_ptr<SchedContext> GetSchedContext();

 protected:
  std::map<std::string, std::string> params_;

  std::mutex mtx_boards_;

  std::list<std::shared_ptr<Board>> boards_;  //所有设备的总和
  std::map<std::string, std::shared_ptr<Board>>
      boards_by_id_;  //根据 id进行排序的board 集合

  std::shared_ptr<std::list<std::shared_ptr<xbrother::transfer::ITransfer>>>
      transfers_;
  bool flag_;  // board 队列有无变化,有变化重新添加采集

  std::shared_ptr<CommandExecutor> executor_;
  std::shared_ptr<SchedulerWorker> worker_;
};
