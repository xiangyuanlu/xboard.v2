#include <dlfcn.h>

#include <cerrno>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>

#include "agent.h"

class iec61850BlobPusher : public IBlobPusher {
  public:
  std::fstream *out;
  int Open(BlobInfo &info) override {
    std::cout << "open file " << std::endl;
    out = new std::fstream("/home/xbrother/COMTRADE/" + info.Key.substr(4, info.Key.size()), std::ios::out);
    std::cout << "open file ok" << std::endl;
    return 1;
  }
  int Write(void *buf, int len) override {
    std::cout << "write file " << std::endl;
    if (len < 0) {
      return -1;
    }
    out->write((const char *)buf, len);
    return 1;
  }
  int Close() override {
    out->close();
    delete out;
    return 0;
  }
};

class SouthPlatform : public ISouthPlatform {
  virtual int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotsValue) override {
    for (auto &&val : spotsValue) {
      std::cout << val.resource_id << "," << val.value << std::endl;
    }

    return 0;
  }

  virtual int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override { return 0; }

  virtual int Control(const std::string &spot_id, const std::string &value) override { return 0; }
  IBlobPusher *BlobPusherCreate() { return new iec61850BlobPusher; };
  int BlobPusherDestory(IBlobPusher *bp) { return 0; };
  virtual int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) override { return 0; }
};
int main() {
  void *handle = dlopen("../../../../dist/plugins/libiec61850_driver.so", RTLD_NOW);

  if (handle == nullptr) {
    std::cout << std::string(dlerror()) << std::endl;
    return 0;
  }

  auto InitDrv = reinterpret_cast<int (*)(ISouthPlatform *)>(dlsym(handle, "InitDrv"));
  auto platform = std::make_shared<SouthPlatform>();
  if (InitDrv != nullptr) {
    InitDrv(platform.get());
    // 新增一个板卡(设备server)，里面那些函数会把板卡信息注入到agent里面的
    auto AddBoard = reinterpret_cast<int (*)(const BoardInfo &)>(dlsym(handle, "AddBoard"));
    if (AddBoard != nullptr) {
      for (int i = 0; i < 1; i++) {
        BoardInfo BrdInfo;
        BrdInfo.name = "bdtest" + std::to_string(i + 1);
        BrdInfo.resource_id = "0_" + std::to_string(i + 1);
        BrdInfo.is_template_board = true;
        BrdInfo.is_collect = true;

        BrdInfo.limit_interval = 1000;  //采集间隔

        BrdInfo.board_type = "2_4_17_2022_1_4_17";  // 文件路径
        BrdInfo.transfer_param = "ip1=192.168.14.68;port=102;timeout=100000";
        BrdInfo.protocol_param = "instance=01;version=1;community=public;localpath=;remotepath=/COMTRADE/;comtrade_interval=5000;" + std::to_string(i + 1);

        AddBoard(BrdInfo);
      }

      std::cout << "add board OK!!" << std::endl;
    }
  }

  // std::this_thread::sleep_for(std::chrono::seconds(10));
  // auto StopBoardCollect =
  //     reinterpret_cast<int (*)(const std::vector<std::string> &)>(dlsym(handle, "StopBoardCollect"));
  // std::vector<std::string> params;
  // std::string bid = "0_1";
  // params.push_back(bid);
  // StopBoardCollect(params);

  // // test write
  // {
  //   // board.board_info_->resource_id + "_" + resourceID
  //   std::string b_id = "0_1";
  //   std::string sp_id = "0_1_3_600_1";
  //   int64_t i_64 = 123456;
  //   std::variant<int64_t, double, std::string> set_v = i_64;
  //   auto ControlFun =
  //       reinterpret_cast<int (*)(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t,
  //       double, std::string> &value)>(
  //           dlsym(handle, "Control"));
  //   if (ControlFun != nullptr) {
  //     ControlFun(b_id, sp_id, set_v);
  //   }
  // }

  std::this_thread::sleep_for(std::chrono::seconds(1));
  auto GetAgentValue = reinterpret_cast<int (*)(const std::vector<std::string> &, std::vector<SpotValue> &)>(dlsym(handle, "GetValue"));

  std::vector<std::string> ids = {"0_1_1_600_1"};
  std::vector<SpotValue> valList;

  auto Control =
      reinterpret_cast<int (*)(const std::string &, const std::string &, const std::variant<int64_t, double, std::string> &)>(dlsym(handle, "Control"));

  std::string board_id = "0_1";
  std::string resource_id_select = "0_1_1_700_1";
  std::string resource_id_control = "0_1_1_700_2";
  std::string resource_id_cancel = "0_1_1_700_3";
  if (Control != nullptr) {
    //    Control(board_id, resource_id_select, long(1));
    //    Control(board_id, resource_id_control, long(1));
    //    Control(board_id, resource_id_cancel, long(1));
  }

  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(1));

    if (GetAgentValue != nullptr) {
      GetAgentValue(ids, valList);
      for (const auto &val : valList) {
        std::cout << val.resource_id << ":" << val.value << val.timestamp << "status : " << val.status << std::endl;
      }
    }

    // if (Control != nullptr) {
    //   // Control("0_1", "0_1_3_1_0", "12.3");
    // }
    std::cout << "alive" << std::endl;
  }
}