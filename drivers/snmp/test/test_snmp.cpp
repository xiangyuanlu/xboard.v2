#include <dlfcn.h>

#include <cerrno>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>

#include "agent.h"

class SouthPlatform : public ISouthPlatform {
  virtual int PushValue(const SpotValue &boardInfo,
                        const std::vector<SpotValue> &spotsValue) override {
    return 0;
  }

  virtual int PullValue(const std::vector<std::string> &ids,
                        std::vector<SpotValue> &values) override {
    return 0;
  }

  virtual int Control(const std::string &spot_id,
                      const std::string &value) override {
    return 0;
  }
  IBlobPusher *BlobPusherCreate() { return nullptr; };
  int BlobPusherDestory(IBlobPusher *bp) { return 0; };
};
int main() {
  void *handle = dlopen("../libsnmp.so", RTLD_NOW);

  if (handle == nullptr) {
    std::cout << std::string(dlerror()) << std::endl;
    return 0;
  }
  auto InitDrv =
      reinterpret_cast<int (*)(ISouthPlatform *)>(dlsym(handle, "InitDrv"));

  if (InitDrv != nullptr) {
    auto platform = std::shared_ptr<SouthPlatform>();

    InitDrv(platform.get());

    auto AddBoard =
        reinterpret_cast<int (*)(const BoardInfo &)>(dlsym(handle, "AddBoard"));
    if (AddBoard != nullptr) {
      for (int i = 0; i < 1; i++) {
        BoardInfo BrdInfo;
        BrdInfo.name = "bdtest" + std::to_string(i + 1);
        BrdInfo.resource_id = "0_" + std::to_string(i + 1);
        BrdInfo.is_template_board = true;
        BrdInfo.is_collect = true;

        BrdInfo.limit_interval = 1000;  //采集间隔

        BrdInfo.board_type = "2_4_17_1072_1_2_1";
        BrdInfo.transfer_param =
            "transfer=UdpServerTransfer;port=1620;timeout=4000";
        BrdInfo.protocol_param =
            "concurrency=3;ip=192.168.5.243;port=161;version=1;community="
            "public;" +
            std::to_string(i + 1);

        AddBoard(BrdInfo);
      }

      std::cout << "add board OK!!" << std::endl;
    }
  }
  // test write
  {
    // board.board_info_->resource_id + "_" + resourceID
    std::string b_id = "0_1";
    std::string sp_id = "0_1_3_600_1";
    int64_t i_64 = 123456;
    std::variant<int64_t, double, std::string> set_v = i_64;
    auto ControlFun = reinterpret_cast<int (*)(
        const std::string &board_id, const std::string &spot_id,
        const std::variant<int64_t, double, std::string> &value)>(
        dlsym(handle, "Control"));
    if (ControlFun != nullptr) {
      ControlFun(b_id, sp_id, set_v);
    }
  }
  auto GetAgentValue = reinterpret_cast<int (*)(
      const std::vector<std::string> &, std::vector<SpotValue> &)>(
      dlsym(handle, "GetValue"));

  std::vector<std::string> ids = {"0_1_1_600_0"};
  std::vector<SpotValue> valList;

  // auto Control =
  //     reinterpret_cast<int (*)(const std::string &, const std::string &,
  //                              const std::variant<int64_t, double,
  //                              std::string> &)>(dlsym(handle, "Control"));
  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(1));

    if (GetAgentValue != nullptr) {
      GetAgentValue(ids, valList);
      for (const auto &val : valList) {
        std::cout << val.resource_id << ":" << val.value << std::endl;
      }
    }

    // if (Control != nullptr) {
    //   // Control("0_1", "0_1_3_1_0", "12.3");
    // }
    std::cout << "alive" << std::endl;
  }
}