#pragma once
#include <condition_variable>
#include <mutex>

#include "../pkg/agent.h"
class CollectWorker {
  public:
  CollectWorker();
  CollectWorker(std::string param);
  ~CollectWorker();

  // ITransfer *transfer_;
};

class LecsAgent : public IAgent {
  public:
  LecsAgent();
  LecsAgent(std::string params);

  ~LecsAgent();

  int Match(std::string params) override;

  int Collect();
  int Control(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t, double, std::string> &value);
  std::list<std::shared_ptr<Board>> boards_;
  std::condition_variable insertion_;
  bool is_control;
  std::mutex mtx;
};