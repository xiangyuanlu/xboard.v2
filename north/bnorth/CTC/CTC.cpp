#include "CTC_client_mgr.h"
#include "CTC_indexer.h"
#include "CTC_server.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "resource/resource_mgr.h"
#include "src/b_center.h"

using internal::pkg::proto::north::XnorthOption;
using namespace xbrother::xboard;

//初始化北向代理，加载动态库会调用一次
//--pl北向平台提供回调接口给北向代理
int InitNorth(INorthPlatform *pl) {
  int ret = BCenter::GetInstance().InitNorth<CTCServer, CTCClientMgr>("CTCBNorth", pl);
  if (ret != 0) return ret;
  auto indexer = std::make_shared<CTCIndexer>();
  if (!ResourceMgr::GetInstance()->InitIndexer(indexer)) return 30;
  return 0;
}

//释放北向代理，在卸载动态库前调用一次，释放所有对象和线程资源
int FreeNorth() { return BCenter::GetInstance().FreeNorth(); }

//更新北向代理选项，自动建立连接、启动推送
//在首次创建和重启时均会调用
int UpdateOption(const XnorthOption &option) { return BCenter::GetInstance().UpdateOption(option); }

//启用北向，参数中只修改北向的状态
int StartOption(const XnorthOption &option) { return 0; }

//暂停北向，参数中只修改北向的状态
//--option北向代理选项
int StopOption(const XnorthOption &option) { return 0; }

//删除北向代理选项，应该释放资源
//--option北向代理选项
int DeleteOption(const XnorthOption &option) { return BCenter::GetInstance().DeleteOption(option); }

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
int DebugConnectionNorth(const XnorthOption &option, std::string &logs);

//高级操作，调试类接口及动态库私有配置接口，调用不频繁，模拟RPC方式实现，比如数据抓包
//--option北向代理选项
//--url新增功能就在此描述接口功能：

//--params不同功能不同格式的字符串参数
//--result不同功能不同格式的字符串返回结果
int AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params,
                    std::string &result) {
  return BCenter::GetInstance().AdvanceRPCNorth(option, url, params, result);
}

//获取北向连接状态
int GetOptionStatus(const XnorthOption &option, std::string &status) {
  return BCenter::GetInstance().GetOptionStatus(option, status);
}

//刷新北向,在点表变更时被调用
int RefreshOption(const XnorthOption &option) { return BCenter::GetInstance().RefreshOption(option); }
