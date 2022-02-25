#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"

#include "internal/pkg/proto/north/north.pb.h"

#include "pkg/util/log/log.h"

using internal::pkg::proto::north::XnorthOption;

#ifdef __cplusplus
extern "C"
{
#endif

	//初始化北向代理，加载动态库会调用一次
	//--pl北向平台提供回调接口给北向代理
	int InitNorth(INorthPlatform * pl) {
		return 0;
	}

	//释放北向代理，在卸载动态库前调用一次，释放所有对象和线程资源
	int FreeNorth() {
		return 0;
	}

	//添加北向代理选项完成后，自动启动推送
	//--option北向代理选项
	int AddOption(const XnorthOption &option) {
		Info("add option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());
		return 0;
	}

	//更新北向代理选项
	//--option北向代理选项
	int UpdateOption(const XnorthOption &option) {
		Info("update option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());
		return 0;
	}

	//删除北向代理选项
	//--option北向代理选项
	int DeleteOption(const XnorthOption &option) {
		Info("delete option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());
		return 0;
	}

	//web更新北向点表时，平台调用该接口，通知北向代理刷新点表信息
	int UpdateTemplateNorth() {
		return 0;
	}

	//获取web界面添加北向代理时所需的通讯参数和协议参数等渲染信息
	//每个动态库支持多种协议，接口只返回请求协议类型的参数
	//--protocol协议类型
	//--params以json格式返回参数信息
	int GetConfigUINorth(const std::string &protocol, std::string &params) {
		return 0;
	}

	//推送测点数据
	//--boardInfo设备信息
	//--spotValue测点数据
	int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotValue) {
		Info("northor begin push value");
		for (auto & sv : spotValue) {
			Info("push value resource_id:{} value:{} status:{} timestamp:{} success",
					sv.resource_id, sv.value, sv.status, sv.timestamp);
		}
		return 0;
	}

	//推送告警数据
	//--alarm告警信息
	//int PushAlarm(const Alarm &alarm);

	//推送配置数据
	//--resource设备信息
	//int PushResource(const BoardInfo &resource);

	//启动北向推送，只修改北向连接的状态
	//--option北向代理选项
	int StartOption(const XnorthOption &option) {
		Info("start option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());
		return 0;
	}

	//停止北向推送，只修改北向连接的状态
	//--option北向代理选项
	int StopOption(const XnorthOption &option) {
		Info("stop option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());
		return 0;
	}

	//是否断点续传
	bool IsBreakResume() {
		return true;
	}

	//测试连接
	//--option北向代理选项
	//--error_codes返回测试结果错误码
	int TestConnectionNorth(const XnorthOption &option, std::vector<int> &error_codes) {
		error_codes.emplace_back(0);
		error_codes.emplace_back(0);
		Info("test connection guid:{} id:{} name:{} target:{} success",
				option.guid(), option.id(), option.name(), option.target());
		return 0;
	}

	//调试连接
	//--option北向代理选项
	//--logs日志信息（json格式、调试信息）
	int DebugConnectionNorth(const XnorthOption &option, std::string &logs) {
		Info("debug connection guid:{} id:{} name:{} target:{} success",
				option.guid(), option.id(), option.name(), option.target());
		return 0;
	}

	//高级操作，调试类接口及动态库私有配置接口，调用不频繁，模拟RPC方式实现，比如数据抓包
	//--option北向代理选项
	//--url新增功能就在此描述接口功能：
	//		capture/status	抓包状态
	//		capture/start	启动抓包
	//		capture/stop	停止抓包
	//--params不同功能不同格式的字符串参数
	//--result不同功能不同格式的字符串返回结果
	int AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result) {
		Info("advancerpc guid:{} id:{} name:{} target:{} url:{} params:{} success",
				option.guid(), option.id(), option.name(), option.target(), url, params);
		return 0;
	}

#ifdef __cplusplus
}
#endif

