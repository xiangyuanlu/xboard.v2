#pragma once
#include <functional>
#include <string>
#include <thread>

#include "internal/pkg/platform/platform.h"
#include "smartdoor_message.h"

namespace xbrother {
namespace xboard {
using LssuedSmartDoorFunc = std::function<int(const std::string &requestJson, std::string &response)>;

class SmartDoorMgr {
 public:
  SmartDoorMgr() = default;
  ~SmartDoorMgr() = default;

 public:
  int Init(INorthPlatform *pl);  //初始化门禁管理器

  void LoopGetEvent();  //循环获取门禁事件

  bool InitSmartDoor(const std::string &request, std::string &response);  //初始化门禁

  bool GetSmartDoor(const std::string &request, std::string &response);  //向门禁控制请求获取门禁配置数据

  bool SetSmartDoor(const ActionType &type, const std::string &request,
                    std::string &response);  //设置门禁，增删改卡、开关门等

  bool ControlSmartDoor(const std::string &url, const std::string &request, std::string &response);

  bool AddICCard(const std::string &request, std::string &response);

  bool DelICCard(const std::string &request, std::string &response);

 private:
  std::thread m_eventThread;  //循环获取事件线程
  LssuedSmartDoorFunc m_lssuedSmartfunc;
};

}  // namespace xboard
}  // namespace xbrother