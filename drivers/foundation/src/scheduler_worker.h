#include <list>
#include <memory>
#include <string>
#include <thread>

#include "base/transfer.h"
#include "board.h"

class AbstractAgent;
class SchedulerWorker {
  public:
  SchedulerWorker();
  SchedulerWorker(std::string param);

  ~SchedulerWorker();

  int Collect();

  std::shared_ptr<xbrother::transfer::ITransfer> transfer_;

  private:
  std::weak_ptr<AbstractAgent> agent_;
  bool threadRun_;
  std::thread collect_thread_;
};