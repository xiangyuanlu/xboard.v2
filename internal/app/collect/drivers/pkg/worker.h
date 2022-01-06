#pragma once

#include "board.h"
#include <list>
#include <map>

class IWorker
{
public:
  virtual int Start();                                //启停采集线程
  virtual int Stop();                                 //停止采集
  virtual int AddBoard(std::shared_ptr<Board> board); //
  virtual int DelBoard(std::string resource_id);
  virtual int UpdateBoard(std::shared_ptr<Board> board);
  virtual int Match(std::string params);

private:
  std::map<std::string, std::string> params; //通讯参数、协议参数（）
  std::list<std::shared_ptr<Board>> boards_;
  bool flag_; // board 队列有无变化,有变化重新添加采集
};