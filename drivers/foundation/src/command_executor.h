#pragma once

#include <base/transfer.h>
#include <command.h>

#include <mutex>
#include <queue>
#include <functional>
#include <map>
#include <memory>
using xbrother::transfer::ITransfer;

class CommandLog;
class CommandExecutor {
  public:
  virtual int Exec(ICommand& cmd, ITransfer& transfer) = 0;
};

class PeriodCommandHandler {
  using CommandCallBackFunc = std::function<int(Command&, XbrotherStatus)>;
  public:
  PeriodCommandHandler();
  ~PeriodCommandHandler() = default;

  void RegisterCmdFunc(CommandCallBackFunc func);
  void AddPeriodCommand(Command& command);
  void ProcPeriodCommand(Command& command, XbrotherStatus sts);

  private:
  uint64_t GetTimestamp();

  private:
  std::function<int(Command&, XbrotherStatus)> cmdCallBack_ = nullptr;
  std::map<ICommand*, uint64_t> cmdTimestamp_;
  int repeatPushInterval_ = -1;
  std::mutex mtxOper_;
};

class PingpongCommandExecutor : public CommandExecutor {
  public:
  PingpongCommandExecutor();
  int Exec(ICommand& cmd, ITransfer& transfer) override;

  private:
  CommandStatus WaitPrevCmd(Board& board);  //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd, uint64_t collectTimeCost);  //把本次的采集命令延时做完，这个等待可能被控制指令打断

  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
  std::unique_ptr<PeriodCommandHandler> periodCommandHandler_;
  std::map<std::string, int> ledValue = {
      {"/sys/devices/platform/leds-gpio/leds/D177-U/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D176-U/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D175-U/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D174-U/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D177-D/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D176-D/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D175-D/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D174-D/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D141/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D142/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D143/brightness", 0},
      {"/sys/devices/platform/leds-gpio/leds/D144/brightness", 0}};
  std::map<std::string, std::string> alarmLed = {
      {"COM1", "/sys/devices/platform/leds-gpio/leds/D181-R/brightness"},
      {"COM2", "/sys/devices/platform/leds-gpio/leds/D180-R/brightness"},
      {"COM3", "/sys/devices/platform/leds-gpio/leds/D179-R/brightness"},
      {"COM4", "/sys/devices/platform/leds-gpio/leds/D178-R/brightness"},
      {"alarm", "/sys/devices/platform/leds-gpio/leds/D12-R/brightness"}};
};