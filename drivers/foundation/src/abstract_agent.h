#pragma once

#include <list>
#include <map>

#include "IAgent.h"
#include "board.h"

class AbstractAgent : public IAgent {
 public:
  int Start() override;                                 //启停采集线程
  int Stop() override;                                  //停止采集
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int UpdateBoard(std::shared_ptr<Board> board) override;
  int Match(std::string params) override;

 protected:
  std::map<std::string, std::string> params_;  //通讯参数、协议参数（）
  std::list<std::shared_ptr<Board>> boards_;
  bool flag_;  // board 队列有无变化,有变化重新添加采集
};