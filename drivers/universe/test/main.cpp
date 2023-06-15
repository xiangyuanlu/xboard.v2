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
  int AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) override { return 0; }
  int AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) override { return 0; }
};
int main() {
  void *handle = dlopen("../../all/libuniverse_driver.so", RTLD_NOW);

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
      BoardInfo BrdInfo;
      BrdInfo.name = "bdtest" + std::to_string(i + 1);
      BrdInfo.resource_id = "0_" + std::to_string(i + 1);
      BrdInfo.is_template_board = true;
      BrdInfo.is_collect = true;

      BrdInfo.limit_interval = 2000;  //采集间隔

      BrdInfo.board_type = "2_4_17_23_3_16_1";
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

  //  AdvancedRPC(const std::string &board_id, const std::string &url, const std::string &params,
  //                               std::string &result)

  auto ARPC = reinterpret_cast<int (*)(const std::string &, const std::string &, const std::string &, std::string &)>(dlsym(handle, "AdvancedRPC"));

  std::this_thread::sleep_for(std::chrono::seconds(5));
  std::string log;
  ARPC("0_1", "capture/start", R"({"resource_id":"0_1","ip":"192.168.4.158","port":3333,"duration":2,"commands":"1,2","status":1})", log);

  // int TestConnection(const std::string &board_id, std::vector<int> &error_codes)

  auto TestConnect = reinterpret_cast<int (*)(const std::string &, std::vector<int> &)>(dlsym(handle, "TestConnection"));

  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5000));

    std::vector<int> errCodes;

    auto cRet = Control("0_1", "0_1_3_1_0", "市电异常");

    std::cout << cRet << std::endl;

    // for (int i = 0; i < errCodes.size(); i++) {
    //   std::cout << "err:" << errCodes[i] << std::endl;
    // }
    // ARPC("0_1", "debug/info", "160001", log);

    // if (GetAgentValue != nullptr) {
    //   GetAgentValue(ids, valList);
    //   if (valList.size() > 0) {
    //     std::cout << valList[0].value << std::endl;
    //   }
    // }

    // std::cout << "write" << std::endl;
    // if (Control != nullptr) {
    //   Control("0_1", "0_1_1_600_0", "1000");
    // }

    // std::cout << log << std::endl;
  }
}