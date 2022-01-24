#pragma once

#include <list>
#include <map>
#include <mutex>
#include <vector>

#include "IAgent.h"
#include "board.h"
// #include "scheduler_worker.h"

class SchedulerWorker;
class AbstractAgent : public IAgent {
  public:
  AbstractAgent(const std::string& params);

  public:
  int Start() override;                                 //启停采集线程
  int Stop() override;                                  //停止采集
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int UpdateBoard(std::shared_ptr<Board> board) override;
  int Match(std::string params) override;

  std::shared_ptr<Board> PopBoard();  //从boards_ 列表中弹出一个Board,多个Worker 共享这个Board 列表

  int PushBord(std::shared_ptr<Board> brd);

  protected:
  std::map<std::string, std::string> params_;  //通讯参数、协议参数（） !! 协议参数不应该存放在 Agent里面

  std::mutex mtx_boards_;

  std::list<std::shared_ptr<Board>> boards_;                    //所有设备的总和
  std::map<std::string, std::shared_ptr<Board>> boards_by_id_;  //根据 id进行排序的board 集合
  std::list<std::shared_ptr<Board>> boards_pengding_;           // 正在等待被worker采集的board列表
  std::list<std::shared_ptr<Board>> boards_running_;            // worker 正在做采集的board列表
  bool flag_;                                                   // board 队列有无变化,有变化重新添加采集

  std::string param_agent_;
  std::list<std::shared_ptr<SchedulerWorker>> workers_;
};