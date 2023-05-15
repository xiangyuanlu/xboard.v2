#pragma once
#include <string>

#include "b_define.h"

namespace xbrother {
namespace xboard {
class BCommon {
 public:
  BCommon();
  ~BCommon();

  int GetSysteamInfo(FSURunInfo &fsuInfo);                   //获取状态信息
  int GetRegisterInfo(FUSRegisterInfo &registerInfo);        //获取注册FSU信息
  int SetRegisterInfo(const FUSRegisterInfo &registerInfo);  //设置注册FSU信息
  int GetUpdateInterval(UpdateInterval &interval);           //获取心跳时间间隔
  int SetUpdateInterval(const UpdateInterval &interval);     //设置心跳时间间隔

 private:
  const std::string m_registerPath = "/home/xbrother/bnorth_config/register_config.json";
  const std::string m_intervalPath = "/home/xbrother/bnorth_config/update_interval.json";
};

}  // namespace xboard
}  // namespace xbrother