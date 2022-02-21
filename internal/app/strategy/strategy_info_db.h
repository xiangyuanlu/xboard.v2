#pragma once

#include "internal/pkg/proto/strategy/strategy.pb.h"

using internal::pkg::proto::strategy::StrategyRecord;
using internal::pkg::proto::strategy::GetStrategyListReq;
using internal::pkg::proto::strategy::GetStrategyListResp;
using internal::pkg::proto::strategy::StrategyName;
using internal::pkg::proto::strategy::StrategyNames;
using internal::pkg::proto::strategy::StrategyContent;
using internal::pkg::proto::strategy::PostStrategyStatusReq;
using internal::pkg::proto::strategy::StrategyDesc;

namespace xbrother {
	namespace xboard {

		class IStrategyInfoDB {
			public:
				IStrategyInfoDB() {}

				virtual ~IStrategyInfoDB() {}

				virtual int Init(const std::string &conf) = 0;

				//获取所有的策略记录，包括策略描述及内容
				virtual int GetAllStrategy(std::vector<StrategyRecord> &records) = 0;

				//获取策略列表，支持分页输出
				virtual int GetStrategyList(const GetStrategyListReq* request, GetStrategyListResp* response) = 0;

				//获取某个策略的记录
				virtual int GetStrategyRecord(const StrategyName* request, StrategyRecord* response) = 0;

				//获取某个策略的内容详情
				virtual int GetStrategyContent(const StrategyName* request, StrategyContent* response) = 0;

				//获取某条策略的描述
				virtual int GetStrategyDesc(const StrategyName* request, StrategyDesc* response) = 0;

				//新增或修改某条策略的描述及内容详情
				virtual int UpdateStrategyRecord(const StrategyRecord* record) = 0;

				//新增或修改某条策略的内容详情
				virtual int UpdateStrategyContent(const StrategyContent* content) = 0;

				//新增或修改某条策略的描述
				virtual int UpdateStrategyDesc(const StrategyDesc* desc) = 0;

				//启用或暂停策略的运行
				virtual int UpdateStrategyStatus(const PostStrategyStatusReq* request) = 0;

				//批量删除策略
				virtual int DelStrategy(const StrategyNames* request) = 0;
		};

	} // namespace xboard
} // namespace xbrother
