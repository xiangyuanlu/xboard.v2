#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class UniverseAgent : public AbstractAgent {
  public:
  UniverseAgent(BoardInfo& info);
  ~UniverseAgent();

  /**
   * @brief 判断Agent 是不是同一个
   *
   * @param params Agent参数
   * @return int 0 匹配 else 不匹配
   */
  int Match(std::string params) override;

  private:
};