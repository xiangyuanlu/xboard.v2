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
    std::cout << boardInfo.resource_id << ": " << boardInfo.status << std::endl;
    return 0;
  }

  int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override { return 0; }

  int Control(const std::string &spot_id, const std::string &value) override { return 0; }
  IBlobPusher *BlobPusherCreate() { return nullptr; };
  int BlobPusherDestory(IBlobPusher *bp) { return 0; };
  int GetCollectConfig(std::unordered_map<std::string, std::string> &config) { return 0; };
  int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) override { return 0; }
};
int main() {
  void *handle = dlopen("../libmodbus_driver.so", RTLD_LAZY);

  if (handle == nullptr) {
    std::cout << std::string(dlerror()) << std::endl;
    return 0;
  }

  auto InitDrv = reinterpret_cast<int (*)(ISouthPlatform *)>(dlsym(handle, "InitDrv"));
  if (InitDrv == nullptr) return 0;
  auto platform = std::make_shared<SouthPlatform>();

  InitDrv(platform.get());

  auto AddBoard = reinterpret_cast<int (*)(const BoardInfo &)>(dlsym(handle, "AddBoard"));
  if (AddBoard != nullptr) {
    for (int i = 0; i < 1; i++) {
      BrdInfo.name = "bdtest" + std::to_string(i + 1);
      BrdInfo.resource_id = "0_" + std::to_string(i + 1);
      BrdInfo.is_template_board = true;
      BrdInfo.is_collect = true;

      BrdInfo.limit_interval = 1000;  //采集间隔

      BrdInfo.board_type = "2_4_9_1_1_3_5";
      BrdInfo.transfer_param = "transfer=TcpTransfer;ip=192.168.33.148;port=21006;timeout=2000";
      BrdInfo.protocol_param = "concurrency=1;addr=" + std::to_string(i + 1);
      AddBoard(BrdInfo);
    }

    std::cout << "add board OK!!" << std::endl;
  }

  auto GetAgentValue = reinterpret_cast<int (*)(const std::vector<std::string> &, std::vector<SpotValue> &)>(dlsym(handle, "GetValue"));

  std::vector<std::string> ids = {"0_1_1_600_0"};
  std::vector<SpotValue> valList;

  auto Control =
      reinterpret_cast<int (*)(const std::string &, const std::string &, const std::variant<int64_t, double, std::string> &)>(dlsym(handle, "Control"));

  //  AdvancedRPC(const std::string &board_id, const std::string &url, const
  //  std::string &params,
  //                               std::string &result)

  auto ARPC = reinterpret_cast<int (*)(const std::string &, const std::string &, const std::string &, std::string &)>(dlsym(handle, "AdvancedRPC"));

  std::this_thread::sleep_for(std::chrono::seconds(5));
  std::string log;
  ARPC("0_1", "capture/start", R"({"resource_id":"0_1","ip":"192.168.4.158","port":3333,"duration":2,"commands":"1,2","status":1})", log);

  // int TestConnection(const std::string &board_id, std::vector<int>
  // &error_codes)

  auto TestConnect = reinterpret_cast<int (*)(const std::string &, std::vector<int> &)>(dlsym(handle, "TestConnection"));

  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5000));
    ++i;
    // BrdInfo.limit_interval = 100 + i * 10;
    update(BrdInfo);
    if (i % 10 == 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));

      updateT("2.4.8.9.1.12.1");
      std::cout << "updateT " << std::endl;
    }

    std::cout << "alive " << i << std::endl;
  }
}