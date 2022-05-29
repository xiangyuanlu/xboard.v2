

#pragma once

#include <unordered_map>

#include "abstract_agent.h"
#include "blob_info.h"
#include "iec61850/iec61850board.h"
#include "scheduler_worker.h"

class IEC61850Agent : public AbstractAgent {
  public:
  IEC61850Agent(const std::string& params, std::shared_ptr<IBlobPusher> iblobpusher);
  ~IEC61850Agent();
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;

  void StartTrap(std::string params);
  int Match(std::string params) override;

  iec61850board icdboard;  //自定义的board，包含了一堆model

  std::mutex mu_blobpusher;  // protecting follows
  std::shared_ptr<IBlobPusher> iblobpusher;

  private:
  std::thread trapThread_;
  uint32_t limit_interval = 0;  //扫描间隔

  //  map<ip + port, resource_id>;
};
