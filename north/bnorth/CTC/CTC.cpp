#include "CTC_center.h"

using internal::pkg::proto::north::XnorthOption;
using namespace xbrother::xboard;

#define CTC_EXPORT __attribute__((visibility("default")))

#ifdef __cplusplus
extern "C" {
#endif

//初始化北向代理，加载动态库会调用一次
//--pl北向平台提供回调接口给北向代理
CTC_EXPORT int InitNorth(INorthPlatform *pl) { return CTCCenter::GetInstance().InitNorth(pl); }

//释放北向代理，在卸载动态库前调用一次，释放所有对象和线程资源
CTC_EXPORT int FreeNorth() { return CTCCenter::GetInstance().FreeNorth(); }

//更新北向代理选项，自动建立连接、启动推送
//在首次创建和重启时均会调用
CTC_EXPORT int UpdateOption(const XnorthOption &option) { return CTCCenter::GetInstance().UpdateOption(option); }

//启用北向，参数中只修改北向的状态
CTC_EXPORT int StartOption(const XnorthOption &option) { return 0; }

//暂停北向，参数中只修改北向的状态
//--option北向代理选项
CTC_EXPORT int StopOption(const XnorthOption &option) { return 0; }

//删除北向代理选项，应该释放资源
//--option北向代理选项
CTC_EXPORT int DeleteOption(const XnorthOption &option) { return CTCCenter::GetInstance().DeleteOption(option); }

// web更新北向点表时，平台调用该接口，通知北向代理刷新点表信息
CTC_EXPORT int UpdateTemplateNorth() { return 0; }

//获取web界面添加北向代理时所需的通讯参数和协议参数等渲染信息
//每个动态库支持多种协议，接口只返回请求协议类型的参数
//--protocol协议类型
//--params以json格式返回参数信息
CTC_EXPORT int GetConfigUINorth(const std::string &protocol, std::string &params) { return 0; }

//测试连接
//--option北向代理选项
//--error_codes返回测试结果错误码
CTC_EXPORT int TestConnectionNorth(const XnorthOption &option, std::vector<CTC_EXPORT int> &error_codes) { return 0; }

//调试连接
//--option北向代理选项
//--logs日志信息（json格式、调试信息）
CTC_EXPORT int DebugConnectionNorth(const XnorthOption &option, std::string &logs) { return 0; }

//高级操作，调试类接口及动态库私有配置接口，调用不频繁，模拟RPC方式实现，比如数据抓包
//--option北向代理选项
//--url新增功能就在此描述接口功能：

//--params不同功能不同格式的字符串参数
//--result不同功能不同格式的字符串返回结果
CTC_EXPORT int AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params,
                               std::string &result) {
  return CTCCenter::GetInstance().AdvanceRPCNorth(option, url, params, result);
}

//获取北向连接状态
CTC_EXPORT int GetOptionStatus(const XnorthOption &option, std::string &status) {
  return CTCCenter::GetInstance().GetOptionStatus(option, status);
}

//刷新北向,在点表变更时被调用
CTC_EXPORT int RefreshOption(const XnorthOption &option) { return CTCCenter::GetInstance().RefreshOption(option); }

#ifdef __cplusplus
}
#endif
