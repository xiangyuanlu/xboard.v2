#include "scheduler_worker.h"

#include <sched.h>
#include <stdio.h>

#include <iostream>

#include <sched.h>
#include <stdio.h>

#include "abstract_agent.h"
#include "config/collect_config.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/role/role_manager.h"
#include "log/log.h"
#include "pkg/util/strings/x_split.h"
#include "soemodbus/soe_app.h"
#include "soemodbus/soe_command.h"
using namespace std;

SchedulerWorker::SchedulerWorker(AbstractAgent& agent) : agent_(agent) {
  cpu_index_.store(0);
  try
  {
    if (sysconf(_SC_NPROCESSORS_ONLN) < 1) {
      Error("number of CPUs is less than 1");
      num_cpus_av_.store(1);
    } else {
      num_cpus_av_.store(sysconf(_SC_NPROCESSORS_ONLN));
    }
  }
  catch(const std::exception& e)
  {
    Error("fail to get number of CPUs:{}", e.what());
    num_cpus_av_.store(1);
  }
  catch(...)
  {
    Error("fail to get number of CPUs");
    num_cpus_av_.store(1);
  }
  num_cpus_av_.store(num_cpus_av_ > 2 ? 2 : 1);
}

SchedulerWorker::~SchedulerWorker() {
  disposed_ = true;
  {
    std::lock_guard<std::mutex> lock(mtx_thread_);
    for (auto& thread : threads_) {
      if (thread.joinable()) {
        thread.join();
      }
    }
  }
}

int SchedulerWorker::Concurrency(int num) {
  if (num < 0 || num > static_cast<int>(threads_.size())) {
    Error("SchedulerWorker Concurrency invalid num:{} max:{} cmd_count:{} transfer:{}",
          num, threads_.size(), agent_.commnds_.size(), agent_.paramLine_);
    return -1;
  }

  std::lock_guard<std::mutex> lock(mtx_thread_);
  Info("SchedulerWorker Concurrency request old:{} new:{} cmd_count:{} soe_count:{} transfer:{}",
       concurrency_.load(), num, agent_.commnds_.size(), agent_.soe_commnds_.size(), agent_.paramLine_);
  if (num == concurrency_.load()) return 0;
  int index = concurrency_.load();
  if(nullptr != transfer_){
    if(0 == num){
      Info("Concurrency(0)");
      transfer_->Reset("cancel");
      transfer_->Send(nullptr, 0);
    }else{
      Info("Concurrency:{}", num);
      transfer_->Reset("active");
    }
  }
  if (num > index) {  //扩大线程数量
    int processes = num;
    if (agent_.commnds_.size() < num) {
      processes = agent_.commnds_.size();
    }
    if (processes <= 0) {
      concurrency_.store(0);
      Info("SchedulerWorker no read command, skip start collect threads, request:{} transfer:{}",
           num, agent_.paramLine_);
      return 0;
    }
    if (processes > static_cast<int>(collect_thread_parm_.size())) {
      Error("SchedulerWorker processes:{} exceed collect_thread_parm size:{} transfer:{}",
            processes, collect_thread_parm_.size(), agent_.paramLine_);
      return -1;
    }
    concurrency_.store(processes);

    int cmdTrdNum = agent_.commnds_.size() / concurrency_.load();
    for (; index < processes; ++index, ++cpu_index_) {
      if (threads_[index].joinable()) {
        threads_[index].join();
      }

      int cmdIdx = index * cmdTrdNum;
      int cmdNum = cmdTrdNum;
      if (index == processes - 1) {
        cmdNum = agent_.commnds_.size() - cmdIdx;
      }
      std::string transParam = agent_.paramLine_;
      std::thread trd =
          std::thread([this, id = index, transParam, cmdIdx, cmdNum, cpu_index = cpu_index_ % num_cpus_av_]() {
            try
            {
              bind_thread_to_cpu(pthread_self(), cpu_index);
              this->Work(id, transParam, cmdIdx, cmdNum);
            }
            catch(const std::exception& e)
            {
              Error("fail to bind thread to cpu:{}", e.what());
            }
            catch(...)
            {
              Error("fail to bind thread to cpu");
            }
          });
      threads_[index] = std::move(trd);
      CollectThreadParm parm(0, cmdIdx, cmdNum);
      collect_thread_parm_[index] = parm;
    }
    Info("start {} threads", processes);
  } else {  //缩小线程数量
    Info("start join collect thread index:{} num:{}....", index,num);
    int target_concurrency = num;  // 保存目标并发数
    concurrency_.store(num);
    for (; num < index; ++num) {
      if (threads_[num].joinable()) {
        threads_[num].join();
      }
    }
    Info("join collect thread success, index {}, num {}", index, num);
    // 如果所有线程都停止了（target_concurrency == 0），显式关闭 transfer 并清理，确保串口/TCP连接被释放
    if (target_concurrency == 0 && transfer_ != nullptr) {
      Info("All threads stopped, closing transfer to release serial port/TCP connection");
      transfer_->Close();
      transfer_.reset();  // 清理 transfer_，触发 ComTransfer/TcpTransfer 析构函数
    }
  }
  return 0;
}

int SchedulerWorker::Work(int id, const std::string& tranferParam, int cmdIdx, int cmdNum) {
  if (cmdIdx < 0 || cmdNum < 1) {
    Error("order number is less than threads");
    return -1;
  }  //分配的命令数量还不够1 直接退出
  //创建 Tranfer
  auto transPtr = xbrother::transfer::CreateTransfer(tranferParam.c_str());
  if (transPtr == nullptr) {
    return -1;
  }
  std::shared_ptr<xbrother::transfer::ITransfer> transfer(transPtr, [](xbrother::transfer::ITransfer* trans) { xbrother::transfer::Destory(trans); });
  //同步添加TCP设备时每添加一个设备会连接一次，若tcp连接不存在，每次连接需等待超时，影响批量添加设备的实效性
  // if (transfer != nullptr) {
  //   transfer->Connect();
  // }
  transfer_ = transfer;
  const bool is_lua_udp_server =
      tranferParam.find("transfer=LuaUdpServerTransfer") !=
      std::string::npos;
  const bool is_tcp_client =
      tranferParam.find("transfer=TcpTransfer") != std::string::npos;
  const bool close_transfer_on_standby =
      is_lua_udp_server || is_tcp_client;
  bool standby_transfer_closed = false;
  pthread_setname_np(pthread_self(), "collect");

  std::vector<std::shared_ptr<ICommand>> commnds;
  //处理优先级配置
  Debug("transParams of this scheduler:{}", tranferParam);
  ProcessPriority(cmdIdx, cmdNum, commnds);
  int collect_index = 0;  //首轮所有优先级的命令都要采集一次
  Info("{} thread has been started!, order begin {}, num {}", tranferParam,
       cmdIdx, cmdNum);
  collect_thread_parm_[id].execnum_ = 0;
  for (;;) {
    // 备机空转：如果当前节点不是主机，则不执行采集命令，等待角色切换
    if (!xbrother::RoleManager::Instance().IsMaster()) {
      if (!standby_transfer_closed) {
        if (close_transfer_on_standby && transfer->IsConnected()) {
          Info("standby closes transfer connection:{}", tranferParam);
          transfer->Close();
        }
        standby_transfer_closed = true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      // 仍需检查销毁和并发退出条件
      if (disposed_.load() || 0 == concurrency_.load() ||
          id >= concurrency_.load()) {
        return 0;
      }
      continue;
    }
    if (standby_transfer_closed) {
      if (close_transfer_on_standby) {
        transfer->Reset("active");
        Info("active resumes transfer connection:{}", tranferParam);
      }
      standby_transfer_closed = false;
    }

    if(0 == concurrency_.load()){
        Error("thread {} id:{} exit, because concurrency_ = zero", tranferParam, id);
        return 0;
    }
    //整个SchedulerWorker要销毁
    if (disposed_.load()) {
      Error("thread {} exit, because SchedulerWorker will be destroyed",
            tranferParam);
      return 0;
    }
    //本线程不在并发线程数量范围内
    if ((id >= concurrency_.load()) || (concurrency_.load() == 0)) {
      Error("thread {} exit, because id|{} > concurrency_|{}", tranferParam, id,
            concurrency_.load());
      return 0;
    }
    if (agent_.commnds_.empty() && agent_.soe_commnds_.empty()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    int deletedNum = 0;

    for (int i = 0; i < commnds.size();) {
      if (!xbrother::RoleManager::Instance().IsMaster()) {
        break;
      }

      if(0 == concurrency_.load()){
          Error("thread {} id:{} exit, because concurrency_ = zero", tranferParam, id);
          return 0;      
      }

      if (disposed_.load()) {
        Error("thread {} exit, because SchedulerWorker will be destroyed",
              tranferParam);
        return 0;
      }

      if ((id >= concurrency_.load()) || (concurrency_.load() == 0)) {
        Error("thread {} exit, because id|{} > concurrency_|{}", tranferParam,
              id, concurrency_.load());
        return 0;
      }

      // 用于标记程序还在运行
      ++collect_thread_parm_[id].execnum_;

      auto cmd = commnds[i];
      {
        //优先级采集
        auto cmd_ptr = std::dynamic_pointer_cast<Command>(cmd);
        if (collect_index % cmd_ptr->priority_ != cmd_ptr->group_in_priority_) {
          i++;
          continue;
        }
      }

      std::shared_ptr<Board> board = cmd->board_.lock();
      if (board != nullptr) {
        if (board->Deleted) {
          ++deletedNum;
          ++i;
          continue;
        }
        //监察是否存在写命令，优先处理写指令,要从整个Agent去看
        std::shared_ptr<ICommand> cmdWr = agent_.GetControlCommand();
        try {
          if (cmdWr != nullptr) {
            agent_.executor_->Exec(*cmdWr, *transfer);
            continue;
          }
          int rc = agent_.executor_->Exec(*cmd, *transfer);
          if (CommandFinished(rc)) {
            i++;
          }
        } catch (const std::exception& e) {
          Error("exec cath exception {}", e.what());
          // 执行出异常了，也要跳过该指令，以免阻塞
          ++i;
        } catch (...) {
          Error("exec cath exception!!!");
          // 执行出异常了，也要跳过该指令，以免阻塞
          ++i;
        }

      } else {
        //设备被删除后退出
        ++deletedNum;
        ++i;
        continue;
      }
    }

    if (!xbrother::RoleManager::Instance().IsMaster()) {
      continue;
    }

    // 兼容只有控制测点没有读测点的场景
    if ((commnds.size() > 0) && (deletedNum == commnds.size())) {
      Error("thread {} exit, all board are deleted", tranferParam);
      return 0;
    }

    // 用于标记程序还在运行
    ++collect_thread_parm_[id].execnum_;

    //监察是否存在写命令，优先处理写指令,要从整个Agent去看
    std::shared_ptr<ICommand> cmdWr = agent_.GetControlCommand();
    if (cmdWr != nullptr) {
      agent_.executor_->Exec(*cmdWr, *transfer);
    }

    if (!xbrother::RoleManager::Instance().IsMaster()) {
      continue;
    }

    ++collect_index;

    if (0 == id && agent_.soe_commnds_.size() > 0) {
      auto& ins = SoeAppImpl::GetInstance();
      if (false == ins.IsInited()) {
        std::string lua_name = "";

        {
          auto cmd = agent_.soe_commnds_[0];
          std::shared_ptr<Board> board = cmd->board_.lock();
          if (board != nullptr && board->board_info_->reserved_fields.find("lua_file") != board->board_info_->reserved_fields.end()) {
            std::string lua_file = "/xbrother/app/xtemplate/protocol/" + lua_name;
            lua_name = board->board_info_->reserved_fields.at("lua_file");
          }
        }

        std::string lua_file = "/xbrother/app/xtemplate/protocol/" + lua_name;
        if (access(lua_file.c_str(), F_OK) != 0) {
          std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
          lua_file = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/protocol/" + lua_name;
        }
        bool lua_f = ins.SetLuaFile(lua_file);
        if (false == lua_f) {
          continue;
        }
        ins.SetTransfer(*transfer);
      }

      for (auto& cmd : agent_.soe_commnds_) {
        if (!xbrother::RoleManager::Instance().IsMaster()) {
          break;
        }
        // 用于标记程序还在运行
        ++collect_thread_parm_[id].execnum_;
        try {
          if (nullptr != cmd) ins.ProcessSoe(cmd);
        } catch (const std::exception& e) {
          Error("exec cath exception {}", e.what());
        } catch (...) {
          Error("exec cath exception!!!");
        }
      }
    }
  }
}

int SchedulerWorker::ProcessPriority(int cmdIdx, int cmdNum, std::vector<std::shared_ptr<ICommand>>& commnds) {
  //-------------------------------优先级--------------------------------//
  //设置配置中的默认优先级，点表中的优先级高于配置中的优先级
  {
    std::string priorityInConfig;
    int priority = 1;

    for (int i = 0; i < cmdNum; i++) {
      auto cmd = std::dynamic_pointer_cast<Command>(agent_.commnds_[cmdIdx + i]);
      if (!cmd->spots_.empty()) {
        switch (cmd->spots_[0]->spot_type) {
          case XbrotherSpotType::SAnalog:
            CollectConfig::Instance().ConfigGet("analog", priorityInConfig);
            break;
          case XbrotherSpotType::SDigit:
            CollectConfig::Instance().ConfigGet("digital", priorityInConfig);
            break;
          case XbrotherSpotType::SControl:
            CollectConfig::Instance().ConfigGet("control", priorityInConfig);
            break;
          case XbrotherSpotType::SAlarm:
            CollectConfig::Instance().ConfigGet("alarm", priorityInConfig);
            break;
          case XbrotherSpotType::SConfig:
            CollectConfig::Instance().ConfigGet("config", priorityInConfig);
            break;
          default:
            priorityInConfig = "1";
            break;
        }

        try {
          priority = std::stoi(priorityInConfig);
        } catch (const std::exception& e) {
          Error("default priority config is wrong! set priority 1");
          priority = 1;
        }
        if (priority == 0) {
          priority = 1;
        }

        if (cmd->priority_ == 0) {
          cmd->priority_ = priority;
        }

        commnds.push_back(agent_.commnds_[cmdIdx + i]);
      }
    }
  }
  //排序 优先级高在前
  std::sort(commnds.begin(), commnds.end(), [](std::shared_ptr<ICommand> p1, std::shared_ptr<ICommand> p2) {
    auto cmd1 = std::dynamic_pointer_cast<Command>(p1);
    auto cmd2 = std::dynamic_pointer_cast<Command>(p2);
    return cmd1->priority_ < cmd2->priority_;
  });
  //确定每个命令在优先级内的分组
  {
    /*
    先按照优先级分队列，然后根据优先级数再对队列内分组，例如优先级为5则队列内有5个组，用采集index%优先级决定每轮采集队列中的哪个组的命令。
    priority:   1        2          3        4          5
              ------   -------   -------   -------    -------
              |cmd1|   |cmd6 |   |cmd11|   |cmd16|    |cmd21|
              |cmd2|   |cmd7 |   |cmd12|   |cmd17|    -------
              |cmd3|   |cmd8 |   -------   -------    |cmd22|
              |cmd4|   -------   |cmd13|   |cmd18|    -------
              |cmd5|   |cmd9 |   |cmd14|   -------    |cmd23|
              -------  |cmd10|   -------   |cmd19|    -------
                       -------   |cmd15|   -------    |cmd24|
                                           |cmd20|    -------
                                           -------    |cmd25|

    */
    std::unordered_map<int, std::vector<std::shared_ptr<ICommand>>> priorityMap;
    //按优先级分队列
    for (int i = 0; i < cmdNum; i++) {
      auto cmd = std::dynamic_pointer_cast<Command>(agent_.commnds_[cmdIdx + i]);
      if (priorityMap.find(cmd->priority_) == priorityMap.end()) {
        std::vector<std::shared_ptr<ICommand>> vec{agent_.commnds_[cmdIdx + i]};
        priorityMap.emplace(cmd->priority_, vec);
      } else {
        priorityMap[cmd->priority_].push_back(agent_.commnds_[cmdIdx + i]);
      }
    }

    //在每个优先级的队列中分组，优先级为10就有10个组，然后确定每条命令在队列中的组号
    for (auto& kv : priorityMap) {
      int groupNums;  //组的数量
      int groupSize;  //组的大小
      groupNums = kv.first;
      if (groupNums < 1) continue;

      if (kv.second.size() > groupNums) {
        groupSize = (kv.second.size() % groupNums) == 0 ? (kv.second.size() / groupNums) : (kv.second.size() / groupNums + 1);
      } else {
        groupSize = 1;
      }

      // groupSize = kv.second.size() > groupNums? kv.second.size() / groupNums + 1 : 1;
      int sizePos = 0;     //组内索引，单位：单个命令
      int groupIndex = 0;  //组索引，单位：组
      for (int i = 0; i < kv.second.size(); i++) {
        auto cmd = std::dynamic_pointer_cast<Command>(kv.second[i]);
        if (sizePos == groupSize) {
          sizePos = 0;
          ++groupIndex;
        }
        cmd->group_in_priority_ = groupIndex;
        Debug("cmd :{},group_in_priority_:{},priority_:{},list.size():{}", i + 1, cmd->group_in_priority_, groupNums, kv.second.size());
        ++sizePos;
      }
    }
  }
  return 0;
}

void SchedulerWorker::bind_thread_to_cpu(pthread_t thread, int cpu_id) {
  try
  {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);         // 清空CPU集合
    CPU_SET(cpu_id, &cpuset);  // 将指定CPU加入集合

    // 设置线程亲和性
    int ret = pthread_setaffinity_np(thread, sizeof(cpu_set_t), &cpuset);
    if (ret != 0) {
      Error("fail to pthread_setaffinity_np");
    } else {
      Info("success to set thread on cpu {}", cpu_id);
    }
  }
  catch(const std::exception& e)
  {
    Error("fail to bind thread to cpu:{}", e.what());
  }
  catch(...)
  {
    Error("fail to bind thread to cpu");
  }
}
