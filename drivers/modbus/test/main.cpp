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
};
int main() {
  void *handle = dlopen("../libmodbus.so", RTLD_NOW);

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
      BoardInfo BrdInfo;
      BrdInfo.name = "bdtest1";
      BrdInfo.resource_id = "0_1";
      BrdInfo.is_template_board = true;
      BrdInfo.is_collect = true;

      BrdInfo.board_type = "2_4_4_20_2_11_1";
      BrdInfo.transfer_param = "transfer=TcpTransfer;ip=192.168.55.1;port=8080";
      BrdInfo.protocol_param = "addr=1";
      AddBoard(BrdInfo);
      std::cout << "aaa" << std::endl;
    }
  }
  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(10));

    std::cout << "alive" << std::endl;
  }
}