#include <list>
#include <string>
#include <thread>

#include "base/transfer.h"
#include "board.h"

class CollectWorker {
  public:
  CollectWorker();
  CollectWorker(std::string param);
  ~CollectWorker();

  int Collect();

  std::shared_ptr<xbrother::transfer::ITransfer> transfer_;
  std::list<std::shared_ptr<Board>> boards_;

  private:
  bool threadRun_;
  std::thread collect_thread_;
};