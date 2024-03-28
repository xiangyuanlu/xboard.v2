#pragma once

#include <list>
#include <map>
#include <vector>

#include "board.h"
#include "command_executor.h"

class Board;
class IAgent {
  public:
  virtual int Start() = 0;                                 //启停采集线程
  virtual int Stop() = 0;                                  //停止采集
  virtual int AddBoard(std::shared_ptr<Board> board) = 0;  //
  virtual int DelBoard(std::string resource_id) = 0;
  virtual int UpdateBoard(std::shared_ptr<Board> board) = 0;
  virtual int Match(std::string params) = 0;
  virtual void SetCommandExecutor(std::shared_ptr<CommandExecutor> cmdExe) = 0;
  virtual int InitAddBoard(std::shared_ptr<Board> board) = 0;
  virtual int StartCollectAfterInit() = 0;

 private:
  std::map<std::string, std::string> params;  //通讯参数、协议参数（）
  std::list<std::shared_ptr<Board>> boards_;
  bool flag_;  // board 队列有无变化,有变化重新添加采集
};