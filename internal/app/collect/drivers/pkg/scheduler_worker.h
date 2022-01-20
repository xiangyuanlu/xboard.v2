#include <list>
#include <string>
#include <thread>

#include "board.h"
#include "iotransfer/base/transfer.h"

class SchedulerWorker {
 public:
  SchedulerWorker();
  SchedulerWorker(std::string param);
  ~SchedulerWorker();

  int AddBoard(std::shared_ptr<Board> board);
  int DelBoard(std::string resource_id);
  int Collect();

  std::shared_ptr<xbrother::transfer::ITransfer> transfer_;
  std::list<std::shared_ptr<Board>> boards_;

 private:
  bool threadRun_;
  std::thread collect_thread_;
};