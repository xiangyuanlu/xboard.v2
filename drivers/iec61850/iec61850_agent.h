#pragma once

#include <unordered_map>

#include "abstract_agent.h"
#include "blob_info.h"
#include "iec61850_board.h"
#include "iec61850_command_executor.h"
#include "iec61850_thread_scheduler.h"
#include "iostream"
#include "protocol/iec61850_command.h"
#include "protocol/iec61850model.h"
#include "protocol/iec61850report.h"
#include "protocol/iec61850reportpool.h"
#include "protocol/iec61850singleconnection.h"
#include "scheduler_worker.h"
#include "spot_value_manager.h"
#include "util/util.h"

class IEC61850Board;

class IEC61850Agent : public AbstractAgent {
 public:
  IEC61850Agent(const std::string &params, IBlobPusher *iblobpusher,
                std::function<int(IBlobPusher *)> blobDestroy);
  ~IEC61850Agent();
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int UpdateBoard(std::shared_ptr<Board> board) override;
  int Match(std::string params) override;
  int ResetAgent();

  std::mutex mu_blobpusher;  // protecting follows
  IBlobPusher *iblobpusher;
  std::function<int(IBlobPusher *)> blobDestroy;

  //   std::vector<std::shared_ptr<iec61850::IBusiness>>
  //       reportpool;  //所有设备的报告业务集合；
  std::vector<std::shared_ptr<iec61850::IBusiness>>
      file_control_pool;  //所有设备的文件业务集合；
  std::vector<std::shared_ptr<iec61850::IBusiness>>
      collect_pool;  //所有设备的读取业务集合；

  std::shared_ptr<iec61850CommandExecutor> iec61850_executor_;  //执行器
  std::shared_ptr<threadscheduler> iec61850_scheduler_;         //调度器
};
