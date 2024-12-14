#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>
#include <interp/runtime_lua.h>

#include <map>
#include <mutex>
#include <queue>
using xbrother::transfer::ITransfer;

class UniverseCommandExecutor : public CommandExecutor {
  public:
  UniverseCommandExecutor(const std::string& luaFile);
  int Exec(ICommand& cmd, ITransfer& transfer) override;

  private:
  RuntimeLua runtime;
 
  CommandStatus WaitPrevCmd(Board& board);      //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd);  //把本次的采集命令延时做完，这个等待可能被控制指令打断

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