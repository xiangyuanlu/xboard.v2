#include <atomic>
#include <thread>

#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"
#include "internal/pkg/platform/platform.h"

#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/util/valuetrans.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

using internal::pkg::proto::north::XnorthOption;
using internal::pkg::proto::common::PushValueReq;

INorthPlatform * northPL = nullptr;
std::vector<std::thread> pushThreadPool;
std::atomic<bool> gPushThreadStatus;
std::atomic<int> gThreadNum(0);

void pushIntervalFunc(int threadNum, int pushinterval) {
	int ret = 0;
	std::vector<std::string> ids;
	ids.emplace_back("0_101_1_1_0");
	ids.emplace_back("0_101_1_2_0");
	ids.emplace_back("0_101_1_3_0");
	ids.emplace_back("0_101_1_4_0");
	ids.emplace_back("0_101_1_5_0");

	Info("test north interval push threadNum:{} started success", threadNum);
	while (gPushThreadStatus) {
		std::vector<SpotValue> values;
		ret = northPL->GetSnapValue(ids, values);
		if (ret != SUCCESS_X) {
			Error("GetSnapValue failed:{}", getErrMsg(ret));
		}

		Info("test north interval push threadNum:{} push count:{} values", threadNum, values.size());
		std::this_thread::sleep_for(std::chrono::milliseconds(5000));
	}
	Info("test north interval push threadNum:{} stopped success", threadNum);
}

void pushRealTimeFunc(int threadNum) {
	std::shared_ptr<xbrother::IQueue> valueQueue_;
	int ret = northPL->SubscribeValue(valueQueue_);
	if (ret != SUCCESS_X) {
		Error("SubscribeValue failed:{}", getErrMsg(ret));
		return;
	}

	bool hasValue = false;

#ifdef PUSHDIRECT
	uintptr_t bvPtr;
	uintptr_t svsPtr;
#else
	int size = 0;
	std::string data;
	SpotValue boardInfo;
	PushValueReq request;
	std::vector<SpotValue> spotValues;
#endif

	Info("test north realtime push threadNum:{} started success", threadNum);
	while (gPushThreadStatus) {
#ifdef PUSHDIRECT
		if (valueQueue_->Size() >= 2) {
			valueQueue_->Pop(bvPtr);
			valueQueue_->Pop(svsPtr);
			hasValue = true;
		} else {
			bvPtr = svsPtr = 0;
			hasValue = false;
		}

		SpotValue *bv = (SpotValue*)bvPtr;
		std::vector<SpotValue> *svs = (std::vector<SpotValue>*)svsPtr;
#else
		hasValue = valueQueue_->Pop(data);
#endif

		if (hasValue) {
#ifndef PUSHDIRECT
			//解包队列数据，如果失败丢弃数据
			if (!request.ParseFromString(data)) {
				Error("ParseFromString failed");
				continue;
			}

			//转成内部结构
			SpotValue_Proto2Agent(request.board(), &boardInfo);
			size = request.spots_size();
			spotValues.resize(size);
			for (int i = 0; i < size; ++i) {
				SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
			}
#endif

#ifdef PUSHDIRECT
			//ret = northors[i]->PushValue(*bv, *svs);
			Info("test north realtime push threadNum:{} push count:{} values", threadNum, svs->size());
#else
			//ret = northors[i]->PushValue(boardInfo, spotValues);
			Info("test north realtime push threadNum:{} push count:{} values", threadNum, spotValues.size());
#endif
			if (ret != SUCCESS_X) {
				Error("test north realtime push thread {} push failed:{}",
						threadNum, getErrMsg(ret));
			}
		}

#ifdef PUSHDIRECT
		if (bv) delete bv;
		if (svs) delete svs;
#endif

		if (!hasValue) {//队列没数据则休眠
			Info("test north realtime push threadNum:{} has no data to consume, waiting for queue data...", threadNum);
			std::this_thread::sleep_for(std::chrono::milliseconds(1000));
		}
	}
	Info("test north realtime push threadNum:{} stopped success", threadNum);
}

#ifdef __cplusplus
extern "C"
{
#endif

	//初始化北向代理，加载动态库会调用一次
	//--pl北向平台提供回调接口给北向代理
	int InitNorth(INorthPlatform * pl) {
		northPL = pl;
		gPushThreadStatus = true;
		return 0;
	}

	//释放北向代理，在卸载动态库前调用一次，释放所有对象和线程资源
	int FreeNorth() {
		gPushThreadStatus = false;
		for (auto & t : pushThreadPool) {
			t.join();
		}
		return 0;
	}

	//更新北向代理选项
	//--option北向代理选项
	int UpdateOption(const XnorthOption &option) {
		Info("update option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());

		if (option.timingpush() == 1) {//周期推送
			pushThreadPool.emplace_back(&pushIntervalFunc, ++gThreadNum, option.pushinterval());
		} else {//实时推送
			pushThreadPool.emplace_back(&pushRealTimeFunc, ++gThreadNum);
		}
		return 0;
	}

	//删除北向代理选项
	//--option北向代理选项
	int DeleteOption(const XnorthOption &option) {
		Info("delete option guid:{} id:{} name:{} target:{} breakpoint:{} continuetime:{} timingpush:{} pushinterval:{} protocol:{} success",
				option.guid(), option.id(), option.name(), option.target(), option.breakpoint(), option.continuetime(), option.timingpush(), option.pushinterval(), option.protocol());
		return 0;
	}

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

