#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class Iec104Agent : public AbstractAgent {
 public:
  Iec104Agent(const BoardInfo& info);
  ~Iec104Agent();
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;

  // void StartTrap(std::string params);

 private:
  // std::thread trapThread_;  //线程句柄
  // uint32_t limit_interval;  //扫描间隔
};