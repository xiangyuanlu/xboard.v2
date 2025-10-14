#include <iostream>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "xlinks_center.h"

using internal::pkg::proto::north::XnorthOption;
using xbrother::xboard::xlinksCenter;

#ifdef __cplusplus
extern "C" {
#endif

// 初始化北向代理，加载动态库时调用一次
// pl: 北向平台提供的回调接口
int InitNorth(INorthPlatform* pl) {
  return xlinksCenter::GetInstance().InitNorth(pl);
}

// 释放北向代理，卸载动态库前调用一次
int FreeNorth() { return xlinksCenter::GetInstance().FreeNorth(); }

// 添加北向代理选项
// option: 北向代理选项
int AddOption(const XnorthOption& option) {
  return xlinksCenter::GetInstance().AddOption(option);
}

// 更新北向代理选项
// option: 北向代理选项
int UpdateOption(const XnorthOption& option) {
  return xlinksCenter::GetInstance().UpdateOption(option);
}

// 删除北向代理选项
// option: 北向代理选项
int DeleteOption(const XnorthOption& option) {
  return xlinksCenter::GetInstance().DeleteOption(option);
}

// 启用北向推送
// option: 北向代理选项
int StartOption(const XnorthOption& option) {
  return xlinksCenter::GetInstance().StartOption(option);
}

// 暂停北向推送
// option: 北向代理选项
int StopOption(const XnorthOption& option) {
  return xlinksCenter::GetInstance().StopOption(option);
}

// 获取北向连接状态
// option: 北向代理选项
// status: 返回状态字符串
int GetOptionStatus(const XnorthOption& option, std::string& status) {
  return xlinksCenter::GetInstance().GetOptionStatus(option, status);
}

// 刷新北向（重新推送资源）
// option: 北向代理选项
int RefreshOption(const XnorthOption& option) {
  return xlinksCenter::GetInstance().RefreshOption(option);
}

// 高级RPC接口
// option: 北向代理选项
// url: 功能URL
// params: 参数字符串
// result: 返回结果
int AdvanceRPCNorth(const XnorthOption& option, const std::string& url,
                    const std::string& params, std::string& result) {
  return xlinksCenter::GetInstance().AdvanceRPCNorth(option, url, params,
                                                      result);
}

// 调试连接
// params: 返回调试信息（JSON格式）
int DebugConnectionNorth(std::string& params) {
  return xlinksCenter::GetInstance().DebugConnectionNorth(params);
}

#ifdef __cplusplus
}
#endif

