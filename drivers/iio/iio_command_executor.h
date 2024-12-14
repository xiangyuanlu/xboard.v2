#pragma once

#include <base/transfer.h>
#include <command_executor.h>

class IIOCommandExecutor : public CommandExecutor {
 public:
  IIOCommandExecutor();
  int Exec(ICommand& cmd, ITransfer& transfer) override;

 private:
  CommandStatus WaitPrevCmd(Board& board);  //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd);  //把本次的采集命令延时做完，这个等待可能被控制指令打断

  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
  std::unique_ptr<PeriodCommandHandler> periodCommandHandler_;
  std::unordered_map<std::string, std::string> ioLed = {
      {"/sys/class/am335x_adc/chan1",
       "/sys/devices/platform/leds-gpio/leds/D177-U/brightness"},
      {"/sys/class/am335x_adc/chan3",
       "/sys/devices/platform/leds-gpio/leds/D176-U/brightness"},
      {"/sys/class/am335x_adc/chan5",
       "/sys/devices/platform/leds-gpio/leds/D175-U/brightness"},
      {"/sys/class/am335x_adc/chan7",
       "/sys/devices/platform/leds-gpio/leds/D174-U/brightness"},
      {"/sys/class/am335x_adc/chan0",
       "/sys/devices/platform/leds-gpio/leds/D177-D/brightness"},
      {"/sys/class/am335x_adc/chan2",
       "/sys/devices/platform/leds-gpio/leds/D176-D/brightness"},
      {"/sys/class/am335x_adc/chan4",
       "/sys/devices/platform/leds-gpio/leds/D175-D/brightness"},
      {"/sys/class/am335x_adc/chan6",
       "/sys/devices/platform/leds-gpio/leds/D174-D/brightness"},
      {"/dev/do2", "/sys/devices/platform/leds-gpio/leds/D141/brightness"},
      {"/dev/do4", "/sys/devices/platform/leds-gpio/leds/D142/brightness"},
      {"/dev/do1", "/sys/devices/platform/leds-gpio/leds/D143/brightness"},
      {"/dev/do3", "/sys/devices/platform/leds-gpio/leds/D144/brightness"}};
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