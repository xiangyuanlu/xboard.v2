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
  IBlobPusher *BlobPusherCreate() { return nullptr; };
  int BlobPusherDestory(IBlobPusher *bp) { return 0; };
  int GetCollectConfig(std::unordered_map<std::string, std::string> &config) { return 0; };
  virtual int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) override { return 0; }
};
int main() {
  void *handle = dlopen("../libsantak.so", RTLD_NOW);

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

        BrdInfo.limit_interval = 1000;  //采集间隔

        BrdInfo.board_type = "2_4_17_305_1_4_1";
        BrdInfo.transfer_param = "transfer=TcpTransfer;ip=192.168.14.46;port=8000;timeout=2000";
        BrdInfo.protocol_param = "concurrency=1;addr=" + std::to_string(i + 1);
        AddBoard(BrdInfo);
      }

      std::cout << "add board OK!!" << std::endl;
    }
  }

  auto GetAgentValue = reinterpret_cast<int (*)(const std::vector<std::string> &, std::vector<SpotValue> &)>(dlsym(handle, "GetValue"));

  std::vector<std::string> ids = {"0_1_2_688_0", "0_1_1_616_0", "0_1_1_617_0", "0_1_1_618_0", "0_1_1_619_0", "0_1_2_689_0", "0_1_1_620_0",
                                  "0_1_1_621_0", "0_1_1_622_0", "0_1_1_623_0", "0_1_1_624_0", "0_1_2_690_0", "0_1_2_691_0", "0_1_2_692_0",
                                  "0_1_2_693_0", "0_1_2_694_0", "0_1_2_695_0", "0_1_2_696_0", "0_1_2_697_0"};
  std::vector<SpotValue> valList;

  // auto Control =
  //     reinterpret_cast<int (*)(const std::string &, const std::string &,
  //                              const std::variant<int64_t, double,
  //                              std::string> &)>(dlsym(handle, "Control"));
  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(1));

    if (GetAgentValue != nullptr) {
      GetAgentValue(ids, valList);

      for (auto &&sv : valList) {
        std::cout << sv.resource_id << ":" << sv.value << std::endl;
      }
      if (valList.size() > 0) {
      }
    }

    // if (Control != nullptr) {
    //   // Control("0_1", "0_1_3_1_0", "12.3");
    // }
    std::cout << "alive" << std::endl;
  }
}