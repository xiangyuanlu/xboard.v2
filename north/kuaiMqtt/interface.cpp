#include <iostream>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "kuaiMqtt_center.h"

using internal::pkg::proto::north::XnorthOption;
using xbrother::xboard::KuaiMqttCenter;

#ifdef __cplusplus
extern "C" {
#endif

//初始化北向代理，加载动态库会调用一次
//--pl北向平台提供回调接口给北向代理
int InitNorth(INorthPlatform *pl) { return KuaiMqttCenter::GetInstance().InitNorth(pl); }

//释放北向代理，在卸载动态库前调用一次，释放所有对象和线程资源
int FreeNorth() { return KuaiMqttCenter::GetInstance().FreeNorth(); }

//更新北向代理选项，自动建立连接、启动推送
//--option北向代理选项
int UpdateOption(const XnorthOption &option) { return KuaiMqttCenter::GetInstance().UpdateOption(option); }

//删除北向代理选项，自动释放连接、停止推送
//--option北向代理选项
int DeleteOption(const XnorthOption &option) { return KuaiMqttCenter::GetInstance().DeleteOption(option); }

//启用北向推送，只修改北向连接的状态
//--option北向代理选项
int StartOption(const XnorthOption &option) { return KuaiMqttCenter::GetInstance().StartOption(option); }

//暂停北向推送，只修改北向连接的状态
//--option北向代理选项
int StopOption(const XnorthOption &option) { return KuaiMqttCenter::GetInstance().StopOption(option); }

// web更新北向点表时，平台调用该接口，通知北向代理刷新点表信息
int UpdateTemplateNorth();

//获取web界面添加北向代理时所需的通讯参数和协议参数等渲染信息
//每个动态库支持多种协议，接口只返回请求协议类型的参数
//--protocol协议类型
//--params以json格式返回参数信息
int GetConfigUINorth(const std::string &protocol, std::string &params);

//测试连接
//--option北向代理选项
//--error_codes返回测试结果错误码
int TestConnectionNorth(const XnorthOption &option, std::vector<int> &error_codes);

//调试连接
//--option北向代理选项
//--logs日志信息（json格式、调试信息）
int DebugConnectionNorth(const XnorthOption &option, std::string &logs) { return KuaiMqttCenter::GetInstance().DebugConnectionNorth(logs); }

//高级操作，调试类接口及动态库私有配置接口，调用不频繁，模拟RPC方式实现，比如数据抓包
//--option北向代理选项
//--url新增功能就在此描述接口功能：
//		capture/status	抓包状态
//		capture/start	启动抓包
//		capture/stop	停止抓包
//--params不同功能不同格式的字符串参数
//--result不同功能不同格式的字符串返回结果
int AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result) {
  return KuaiMqttCenter::GetInstance().AdvanceRPCNorth(option, url, params, result);
}
//获取北向连接状态
int GetOptionStatus(const XnorthOption &option, std::string &status) { return KuaiMqttCenter::GetInstance().GetOptionStatus(option, status); }

//刷新北向
int RefreshOption(const XnorthOption &option) { return KuaiMqttCenter::GetInstance().RefreshOption(option); }

#ifdef __cplusplus
}
#endif
