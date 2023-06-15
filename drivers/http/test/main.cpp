#include <dlfcn.h>

#include <cerrno>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>

#include "agent.h"

class SouthPlatform : public ISouthPlatform {
  int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotsValue) override {
    // std::cout << boardInfo.resource_id << ": " << boardInfo.status <<
    // std::endl;
    return 0;
  }

  int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override { return 0; }

  int Control(const std::string &spot_id, const std::string &value) override { return 0; }
  IBlobPusher *BlobPusherCreate() { return nullptr; };
  int BlobPusherDestory(IBlobPusher *bp) { return 0; };
  int GetCollectConfig(std::unordered_map<std::string, std::string> &config) { return 0; };
  int AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) override { return 0; }
  int AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) override { return 0; }
};
int main() {
  void *handle = dlopen("../../all/libhttp_driver.so", RTLD_LAZY);

  if (handle == nullptr) {
    std::cout << std::string(dlerror()) << std::endl;
    return 0;
  }

  auto InitDrv = reinterpret_cast<int (*)(ISouthPlatform *)>(dlsym(handle, "InitDrv"));
  if (InitDrv == nullptr) return 0;
  auto platform = std::make_shared<SouthPlatform>();

  InitDrv(platform.get());

  auto AddBoard = reinterpret_cast<int (*)(const BoardInfo &)>(dlsym(handle, "AddBoard"));
  std::cout << "aaaaaaaaaaaa!!" << std::endl;
  BoardInfo BrdInfo;
  if (AddBoard != nullptr) {
    for (int i = 0; i < 1; i++) {
      BrdInfo.name = "bdtest" + std::to_string(i + 1);
      BrdInfo.resource_id = "0_" + std::to_string(i + 1);
      BrdInfo.is_template_board = true;
      BrdInfo.is_collect = true;
      BrdInfo.limit_interval = 20;  //采集间隔
      BrdInfo.protocol = "http";
      BrdInfo.driver = "libhttp_driver.so";
      BrdInfo.board_type = "2_3_1_1_1_20_2";
      BrdInfo.transfer_param = "transfer=TcpTransfer;ip=192.168.33.148;port=22006;timeout=2000";
      BrdInfo.protocol_param = "addr=" + std::to_string(i + 1);
      BrdInfo.interrupt_rule_param = "status_rule=1;param=5";
      AddBoard(BrdInfo);
    }

    std::cout << "add board OK!!" << std::endl;
  }

  auto update = reinterpret_cast<int (*)(const BoardInfo &)>(dlsym(handle, "UpdateBoard"));
  auto updateT = reinterpret_cast<int (*)(const std::string &)>(dlsym(handle, "UpdateTemplate"));

  int i = 0;

  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5000));
    // ++i;
    // // BrdInfo.limit_interval = 100 + i * 10;
    // update(BrdInfo);
    // if (i % 10 == 0) {
    //   std::this_thread::sleep_for(std::chrono::milliseconds(1000));

    //   updateT("2.4.8.9.1.12.1");
    //   std::cout << "updateT " << std::endl;
    // }

    // std::cout << "alive " << i << std::endl;
  }
}