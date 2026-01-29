#pragma once
#include <condition_variable>
#include <mutex>
#include <thread>
#include <variant>

#include "base/transfer.h"
#include "packet.h"
#include "spot.h"
enum CommandType
{
  WriteCommand = 0,
  ReadCommand = 1
};
enum CommandStatus
{
  kStatusUnkown = 0xff,    //未知状态
  kStatusOK = 0x00,        //执行成功，
  kStatusSkiped = 0x01,    //命令被跳过
  kStatusNoBoard = 0x02,   //命令board不存在
  kStatusSchedOut = 0x03,  //命令被更高优先级的命令抢占
  kStatusStop = 0x04,      //停止采集

  kStatusSendFail = 0x10,     //命令请求数据发送失败
  kStatusNoResponse = 0x11,   //没有回包
  kStatusResponseErr = 0x12,  //回包错误

  kStatusLimitOut = 0x0100,  //执行超限
  kStatusCancel = 0x120,        //cancel
};

/**
 * @brief 是否完成命令执行(在重试次数内是否成功)
 *
 * @param sts
 * @return true
 * @return false
 */
inline bool CommandFinished(int sts) {
  // if (((sts & 0xf0) == 0x10) && ((sts & 0x0100) == 0)) {  //执行出错 ，但是次数没超限
  //   return false;
  // }
  if (sts == CommandStatus::kStatusSchedOut) {  //被控制指令抢占也不算完成
    return false;
  }
  return true;
}

/**
 * @brief 判断命令是否完成一次真正的收发包
 *
 * @param sts
 * @return true
 * @return false
 */
inline bool CommandRealDO(int sts) {
  if (sts == 0) return true;              //执行成功
  if ((sts & 0xf0) == 0x10) return true;  //执行失败
  return false;
}

inline bool CommandSended(int sts) {
  if (sts == 0) return true;              //执行成功
  if ((sts & 0xf0) == 0x10) return true;  //执行失败
  return false;
}
inline bool CommandReceived(int sts) {
  if (sts == 0) return true;                                           //执行成功
  if ((sts & 0xff) == CommandStatus::kStatusResponseErr) return true;  //回包错误
  return false;
}

class ICommand {
  public:
  std::weak_ptr<Board> board_;
  ICommand(){};
  virtual ~ICommand(){};

  virtual std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) = 0;
};

class Command : public ICommand {
  friend class BoardState;
  friend class PackageCapture;
  friend class CommandLog;

  public:
  uint32_t id_;
  CommandType command_type_;  // 命令类型

  decltype(std::chrono::system_clock::now()) execTime_;  //命令开始执行时间
  std::shared_ptr<PacketBase> request_;

  std::shared_ptr<PacketBase> response_;

  uint32_t priority_ = 0;  //命令优先级：多少个采集周期采集一次 0:未设置 1:每轮都采 2：每两轮采一次 ············
  uint32_t group_in_priority_ = 0;  //优先级队列内分组的组号
  uint64_t last_collect_timestamp_;
  std::vector<std::shared_ptr<Spot>> spots_;

  bool forceExec_ = false;  //强制执行，在停止采集的状态下，还是要去执行
  bool skiped = false;      //忽略此命令的执行
  bool inDebug = false;     //此命令是否处于调试状态
  int debugCnt_ = 0;        //调试执行的次数
  bool inTrace = false;     //是否抓包
  int retryNum_ = 0;
  int Wait();
  int SetPriority(int priority);
  int Notify(int sts);
  virtual int DO(int sts);
  XbrotherStatus xSts_ = XbrotherStatus::UnKown;
  XbrotherStatus xStsPrev_ = XbrotherStatus::UnKown;
  uint8_t reason_ = XbrotherComReason::OK;
  std::map<std::string, std::string> spotidToUnit_;

 private:
  int cmdSts_ = -1;  //命令执行状态
  std::mutex mtxWait_;
  std::condition_variable condWait_;
};
