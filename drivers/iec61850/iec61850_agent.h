#pragma once

#include <unordered_map>

#include "abstract_agent.h"
#include "blob_info.h"
#include "scheduler_worker.h"

class IEC61850Board;

class IEC61850Agent : public AbstractAgent {
  public:
  IEC61850Agent(const std::string& params, IBlobPusher* iblobpusher, std::function<int(IBlobPusher*)> blobDestroy);
  ~IEC61850Agent();
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int Match(std::string params) override;

  std::mutex mu_blobpusher;  // protecting follows
  IBlobPusher* iblobpusher;
  std::function<int(IBlobPusher*)> blobDestroy;

  private:
};
