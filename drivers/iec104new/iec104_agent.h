#pragma once
#include "abstract_agent.h"

class Iec104Agent : public AbstractAgent {
 public:
  Iec104Agent(const BoardInfo& info);
  ~Iec104Agent();
  int AddBoard(std::shared_ptr<Board> board) override;
  int DelBoard(std::string resource_id) override;
  int UpdateBoard(std::shared_ptr<Board> board) override;
  int initIec104Board(std::shared_ptr<Board> board);
  int InitAddBoard(std::shared_ptr<Board> board) override;
  int StartCollectAfterInit() override;

 private:
};
