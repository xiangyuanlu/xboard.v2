#pragma once

#include "internal/pkg/broker/broker.h"

#ifdef __cplusplus
extern "C"
{
#endif

	//初始化处理器，加载动态库会调用一次
	int InitProcessor();

	//释放处理器，在卸载动态库前调用一次，释放所有对象和线程资源
	int FreeProcessor();

#ifdef PUSHDIRECT
	//处理器处理数据，单进单出
	//--bv和svs要处理的数据指针
	//--broker产生新数据通过broker转发
	int Process(const SpotValue *bv, const std::vector<SpotValue>> *svs, const IBroker *broker);
#else
	//处理器处理数据，单进单出
	//--data要处理的数据（可修改）
	//--broker产生新数据通过broker转发
	int Process(std::string &data, const IBroker *broker);
#endif

#ifdef __cplusplus
}
#endif

