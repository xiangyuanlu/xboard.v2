#pragma once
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

  std::list<std::shared_ptr<Board>> boards_;
};