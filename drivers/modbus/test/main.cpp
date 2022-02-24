#include <dlfcn.h>

#include <cerrno>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>

#include "agent.h"

class SouthPlatform : public ISouthPlatform {
  virtual int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotsValue) override { return 0; }

  virtual int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override { return 0; }

  virtual int Control(const std::string &spot_id, const std::string &value) override { return 0; }
};
int main() {
  void *handle = dlopen("../libmodbus.so", RTLD_NOW);

  if (handle == nullptr) {
    std::cout << std::string(dlerror()) << std::endl;
    return 0;
  }

  auto InitDrv = reinterpret_cast<int (*)(ISouthPlatform *)>(dlsym(handle, "InitDrv"));

  if (InitDrv != nullptr) {
    auto platform = std::shared_ptr<SouthPlatform>();

    InitDrv(platform.get());

    auto AddBoard = reinterpret_cast<int (*)(const BoardInfo &)>(dlsym(handle, "AddBoard"));
    if (AddBoard != nullptr) {
      for (int i = 0; i < 1; i++) {
        BoardInfo BrdInfo;
        BrdInfo.name = "bdtest" + std::to_string(i + 1);
        BrdInfo.resource_id = "0_" + std::to_string(i + 1);
        BrdInfo.is_template_board = true;
        BrdInfo.is_collect = true;

        BrdInfo.limit_interval = 100000;  //采集间隔

        BrdInfo.board_type = "2_4_4_1098_1_1_9";
        BrdInfo.transfer_param = "transfer=TcpTransfer;ip=192.168.33.148;port=21006;timeout=2000";
        BrdInfo.protocol_param = "concurrency=1;addr=" + std::to_string(i + 1);

        // BrdInfo.transfer_param = "transfer=SNMPTransfer;port=162;timeout=2000";
        // BrdInfo.protocol_param = "concurrency=1;ip=192.168.100.1;port=" + std::to_string(i + 1);
        AddBoard(BrdInfo);
      }

      std::cout << "add board OK!!" << std::endl;
    }
  }

  auto GetAgentValue =
      reinterpret_cast<int (*)(const std::vector<std::string> &, std::vector<SpotValue> &)>(dlsym(handle, "GetValue"));

  std::vector<std::string> ids = {"0_1_2_71_0"};
  std::vector<SpotValue> valList;

  auto Control =
      reinterpret_cast<int (*)(const std::string &, const std::string &,
                               const std::variant<int64_t, double, std::string> &)>(dlsym(handle, "Control"));
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    if (GetAgentValue != nullptr) {
      GetAgentValue(ids, valList);
      if (valList.size() > 0) {
        std::cout << valList[0].value << std::endl;
      }
    }

    if (Control != nullptr) {
      Control("0_1", "0_1_1_600_0", "12.3");
    }
    std::cout << "alive" << std::endl;
  }
}