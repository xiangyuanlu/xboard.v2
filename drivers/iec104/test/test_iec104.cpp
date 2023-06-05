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
  virtual int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) override { return 0; }
};
int main() {
  std::cout << "test main start ..." << std::endl;

  void *handle = dlopen(
      "/home/xbrother/xboard.v2/xboard.v2/dist/plugins/libiec104_driver.so",
      RTLD_NOW);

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

        BrdInfo.limit_interval = 200;  //采集间隔

        BrdInfo.board_type = "2_3_2_1_1_1_1";
        BrdInfo.transfer_param =
            "transfer=TcpTransfer;ip=192.168.4.229;port=8000;timeout=2000";
        BrdInfo.protocol_param = "concurrency=1;addr=" + std::to_string(i + 1);
        AddBoard(BrdInfo);
      }

      std::cout << "add board OK!!" << std::endl;
    }
  }

  auto GetAgentValue = reinterpret_cast<int (*)(
      const std::vector<std::string> &, std::vector<SpotValue> &)>(
      dlsym(handle, "GetValue"));

  std::vector<std::string> ids = {
      "1_1_0", "1_2_0", "1_3_0",  "1_4_0",  "1_5_0",  "1_6_0",  "1_7_0",
      "1_8_0", "1_9_0", "1_10_0", "1_11_0", "1_12_0", "1_13_0", "1_14_0"};
  std::vector<SpotValue> valList;

  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(1));

    if (GetAgentValue != nullptr) {
      GetAgentValue(ids, valList);
      for (size_t i = 0; i < valList.size(); i++) {
        std::cout << "id:" << valList[i].resource_id << "  :"
                  << valList[i].value << std::endl;
      }
    }

    // std::cout << "alive" << std::endl;
  }
}