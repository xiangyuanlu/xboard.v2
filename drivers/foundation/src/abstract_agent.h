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
class BoardInfo;
/*
从Agent从获取的一个Board和Transfer,涉及到生命周期的管理
 */

class AbstractAgent : public IAgent, public std::enable_shared_from_this<AbstractAgent> {
  friend class SchedContext;
  friend class SchedulerWorker;

  public:
  AbstractAgent(const BoardInfo& info);

  public:
  int Start() override;                                 //启停采集线程
  int Stop() override;                                  //停止采集
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int UpdateBoard(std::shared_ptr<Board> board) override;
  void SetCommandExecutor(std::shared_ptr<CommandExecutor> cmdExe) override;
  int InitAddBoard(std::shared_ptr<Board> board) override;
  int StartCollectAfterInit() override;
  virtual void RemoveConcurrency(std::shared_ptr<Board> board);

  bool HasControlCommand();                       //是否存在控制指令
  std::shared_ptr<ICommand> GetControlCommand();  //获取控制指令

  /**
   * @brief 判断Agent 是不是同一个
   *
   * @param params Agent参数
   * @return int 0 匹配 else 不匹配
   */
  int Match(std::string params) override;

 protected:
  virtual int AdjustThreadNum(const std::shared_ptr<Board>& board,
                              int thread_num) const;

  int Reset();  //按照设备参数重新组织采集线程
  std::string paramLine_;
  std::map<std::string, std::string> params_;

  std::mutex mtx_boards_;
  std::list<std::shared_ptr<Board>> boards_;                    //所有设备的总和
  std::map<std::string, std::shared_ptr<Board>> boards_by_id_;  //根据 id进行排序的board 集合

  std::list<std::shared_ptr<ICommand>> commandsCtl;     //控制指令(写命令)的列表
  std::vector<std::shared_ptr<ICommand>> commnds_;      //所有Board读命令的集合
  std::vector<std::shared_ptr<ICommand>> soe_commnds_;  //所有Board读命令的集合
  bool flag_;                                           // board 队列有无变化,有变化重新添加采集

  std::shared_ptr<CommandExecutor> executor_;  //命令执行器
  std::shared_ptr<SchedulerWorker> worker_;    //命令调度器
  int threadNum_;                              //线程数
  bool isInit_;
  std::vector<int> thread_num_;
};
