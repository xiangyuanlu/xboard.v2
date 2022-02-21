#include "internal/app/strategy/strategy_interprete_C02.h"
#include "internal/app/strategy/strategy_spot_cache.h"

//#include "internal/pkg/config/interpreteC02conf.h"
#include "internal/pkg/proto/strategy/strategy.pb.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/boarddef/spot_value.h"

using internal::pkg::proto::strategy::StrategyCondition;
using internal::pkg::proto::strategy::StrategyConditionGroup;
using internal::pkg::proto::strategy::StrategyContent;
using internal::pkg::proto::strategy::StrategyAction;
using internal::pkg::proto::strategy::StrategyRecord;
using internal::pkg::proto::strategy::StrategyNames;

#define JUDGE_EQUAL 0
#define JUDGE_NOT_EQUAL 1
#define JUDGE_GREATER 2
#define JUDGE_GREATER_THAN 3
#define JUDGE_LESS 4
#define JUDGE_LESS_THAN 5

namespace xbrother {
	namespace xboard {

		class StrategyConditionC02 {
			public:
				StrategyConditionC02() : time_value_(0), judge_flag_(false), first_flag_(true) {}
				~StrategyConditionC02() {}
				int Parse(const StrategyCondition &condition);
				int GetResourcesFromCondition(std::vector<std::string> &resIDs);
				int Judge(int hms, bool &res);
				bool AndOther();

			private:
				void setConditionOp(const std::string &op);
				int judgeValue(bool &res);
				bool judgeTime(int hms);

			private:
				StrategyCondition condition_;			//策略条件
				unsigned char op_;						//标记符
				int time_value_;						//类型是时间时的值
				double float_value_;					//类型是测点时的值
				bool judge_flag_;
				bool first_flag_;
		};

		int StrategyConditionC02::Parse(const StrategyCondition &condition) {
			condition_.CopyFrom(condition);
			if (condition_.type() == "time") {
				//将23:09:10时间格式转换成时间偏移
				std::vector<std::string> v;
				util::SplitString(condition_.value(), ":", v);
				if (v.size() != 3) return CONDITION_WRONG_TIME;
				time_value_ = atoi(v[0].c_str())*3600 + atoi(v[1].c_str())*60 + atoi(v[2].c_str());
			} else if (condition_.type() == "value") {
				//假设测点值都是浮点或整形
				float_value_ = atof(condition_.value().c_str());
			} else {
				return CONDITION_WRONG_TYPE;
			}

			setConditionOp(condition_.operator_());
			return SUCCESS_X;
		}

		int StrategyConditionC02::GetResourcesFromCondition(std::vector<std::string> &resIDs) {
			if (condition_.type() == "value") resIDs.emplace_back(condition_.key());
			return SUCCESS_X;
		}

		int StrategyConditionC02::Judge(int hms, bool &res) {
			if (condition_.type() == "value") {
				return judgeValue(res);
			} else if (condition_.type() == "time") {
				res = judgeTime(hms);
				return SUCCESS_X;
			}
			return CONDITION_WRONG_TYPE;
		}

		bool StrategyConditionC02::AndOther() {
			return condition_.rel_operator() == "&&";
		}

		void StrategyConditionC02::setConditionOp(const std::string &op) {
			if (op == ">") op_ = JUDGE_GREATER;
			if (op == ">=") op_ = JUDGE_GREATER_THAN;
			if (op == "<") op_ = JUDGE_LESS;
			if (op == "<=") op_ = JUDGE_LESS_THAN;
			if (op == "!=") op_ = JUDGE_NOT_EQUAL;
			op_ = JUDGE_EQUAL;
		}

		int StrategyConditionC02::judgeValue(bool &res) {
			//数据没准备好
			std::pair<std::string, XbrotherStatus> v;
			if (!StrategySpotCache::GetInstance()->GetValue(condition_.key(), v)) {
				return CONDITION_DATA_NOT_READY;
			}

			//数据异常
			if (v.second != Normal) {
				return CONDITION_DATA_ABNORMAL;
			}

			//统一转换成浮点型比较
			double newValue = atof(v.first.c_str());
			switch(op_) {
				case JUDGE_GREATER:
					if (fabs(newValue - float_value_) < 0.0001) res = false;
					else res = newValue > float_value_;
				case JUDGE_GREATER_THAN:
					if (fabs(newValue - float_value_) < 0.0001) res = true;
					else res = newValue >= float_value_;
				case JUDGE_LESS:
					if (fabs(newValue - float_value_) < 0.0001) res = false;
					else res = newValue < float_value_;
				case JUDGE_LESS_THAN:
					if (fabs(newValue - float_value_) < 0.0001) res = true;
					else res = newValue <= float_value_;
				case JUDGE_NOT_EQUAL:
					if (fabs(newValue - float_value_) < 0.0001) res = false;
					else res = newValue != float_value_;
				default:
					res = fabs(newValue - float_value_) < 0.0001;
			}

			return SUCCESS_X;
		}

		bool StrategyConditionC02::judgeTime(int hms) {
			if (op_ == JUDGE_EQUAL) {
				if (hms < time_value_) {
					judge_flag_ = false;
					first_flag_ = false;
					return false;
				} if (hms == time_value_) {
					first_flag_ = false;
					judge_flag_ = true;
					return true;
				} else {
					if (first_flag_) {
						first_flag_ = false;
						judge_flag_ = true;
						return false;
					}
					if (judge_flag_) {
						return false;
					} else {
						judge_flag_ = true;
						return true;
					}
				}
			}

			switch(op_) {
				case JUDGE_GREATER:
					return hms > time_value_;
				case JUDGE_GREATER_THAN:
					return hms >= time_value_;
				case JUDGE_LESS:
					return hms < time_value_;
				case JUDGE_LESS_THAN:
					return hms <= time_value_;
				case JUDGE_NOT_EQUAL:
					return hms != time_value_;
			}

			return hms == time_value_;
		}

		class StrategyGroupC02 {
			public:
				StrategyGroupC02() {}
				~StrategyGroupC02() {}
				int Parse(const StrategyConditionGroup &group);
				int GetResourcesFromGroup(std::vector<std::string> &resIDs);
				int Judge(int hms, bool &res);
				bool AndOther();

			private:
				std::vector<std::shared_ptr<StrategyConditionC02>> conditions_;		//条件组
				std::shared_mutex conditionsLock_;									//读写锁
				std::string rel_operator_;											//与下组的关系
		};

		int StrategyGroupC02::Parse(const StrategyConditionGroup &group) {
			int ret = 0;
			std::shared_ptr<StrategyConditionC02> condition;
			int size = group.conditions_size();
			conditions_.reserve(size);

			for (int i = 0; i < size; ++i) {
				//解析条件组
				condition = std::make_shared<StrategyConditionC02>();
				ret = condition->Parse(group.conditions(i));
				if (ret != SUCCESS_X) {
					Error("parse strategy condition failed:{}", getErrMsg(ret));
					return ret;
				}

				//保存条件组
				conditionsLock_.lock();
				conditions_.emplace_back(condition);
				conditionsLock_.unlock();
			}

			rel_operator_ = group.operator_();
			return SUCCESS_X;
		}

		int StrategyGroupC02::GetResourcesFromGroup(std::vector<std::string> &resIDs) {
			int ret = 0;
			std::shared_lock<std::shared_mutex> lock(conditionsLock_);
			for (auto & condition : conditions_) {
				//GetResourcesFromCondition直接往resIDs中push_back，不能重置再push_back
				ret = condition->GetResourcesFromCondition(resIDs);
				if (ret != SUCCESS_X) {
					Error("get resources from condition failed:{}", getErrMsg(ret));
					return ret;
				}
			}

			return SUCCESS_X;
		}

		int StrategyGroupC02::Judge(int hms, bool &res) {
			int ret = 0;

			//遍历条件组判断条件是否满足
			std::shared_lock<std::shared_mutex> lock(conditionsLock_);
			for (auto & condition : conditions_) {
				ret = condition->Judge(hms, res);
				if (ret != SUCCESS_X) return ret;
				if (res && !condition->AndOther()) break;
				if (!res && condition->AndOther()) break;
			}

			return SUCCESS_X;
		}

		bool StrategyGroupC02::AndOther() {
			return rel_operator_ == "&&";
		}

		class StrategyInfoC02 {
			public:
				StrategyInfoC02() {}
				~StrategyInfoC02() {}
				int Parse(const StrategyContent &content);
				int GetResourcesFromStrategy(std::vector<std::string> &resIDs);
				int Run(int hms, const ActionCallBack &cb);

			private:
				std::vector<std::shared_ptr<StrategyGroupC02>> groups_;		//策略组
				std::shared_mutex groupsLock_;								//读写锁
				StrategyAction action_;										//策略动作
		};

		int StrategyInfoC02::Parse(const StrategyContent &content) {
			int ret = 0;
			std::shared_ptr<StrategyGroupC02> group;
			int size = content.groups_size();
			groups_.reserve(size);

			for (int i = 0; i < size; ++i) {
				//解析策略组
				group = std::make_shared<StrategyGroupC02>();
				ret = group->Parse(content.groups(i));
				if (ret != SUCCESS_X) {
					Error("parse strategy grooup failed:{}", getErrMsg(ret));
					return ret;
				}

				//保存策略组
				groupsLock_.lock();
				groups_.emplace_back(group);
				groupsLock_.unlock();
			}

			action_.CopyFrom(content.action());
			return SUCCESS_X;
		}

		int StrategyInfoC02::GetResourcesFromStrategy(std::vector<std::string> &resIDs) {
			int ret = 0;
			std::shared_lock<std::shared_mutex> lock(groupsLock_);
			resIDs.clear();
			for (auto & group : groups_) {
				//GetResourcesFromGroup直接往resIDs中push_back，不能重置再push_back
				ret = group->GetResourcesFromGroup(resIDs);
				if (ret != SUCCESS_X) {
					Error("get resources from group failed:{}", getErrMsg(ret));
					return ret;
				}
			}

			return SUCCESS_X;
		}

		int StrategyInfoC02::Run(int hms, const ActionCallBack &cb) {
			int ret = 0;
			bool res = false;

			//遍历策略组判断条件是否满足
			std::shared_lock<std::shared_mutex> lock(groupsLock_);
			for (auto & group : groups_) {
				ret = group->Judge(hms, res);
				if (ret != SUCCESS_X) return ret;
				if (res && !group->AndOther()) break;
				if (!res && group->AndOther()) break;
			}

			//满足条件则调用回调函数
			if (res) return cb(action_.key(), action_.value());
			return CONDITION_NOT_SATISFIED;
		}

		StrategyInterpreteC02::StrategyInterpreteC02() {
		}

		StrategyInterpreteC02::~StrategyInterpreteC02() {
		}

		int StrategyInterpreteC02::Init(const std::string &conf) {
			int ret = 0;

			//解析C02策略解释器配置文件
			//std::shared_ptr<InterpreteC02Conf> cfg = std::make_shared<InterpreteC02Conf>();
			//xpack::json::decode_file(conf, *cfg);

			return ret;
		}

		int StrategyInterpreteC02::UpdateStrategy(const StrategyRecord* request) {
			//解析策略内容
			std::shared_ptr<StrategyInfoC02> info = std::make_shared<StrategyInfoC02>();
			int ret = info->Parse(request->content());
			if (ret != SUCCESS_X) {
				Error("parse strategy content failed:{}", getErrMsg(ret));
				return ret;
			}

			//获取策略条件中的测点名称
			std::vector<std::string> resIDs;
			ret = info->GetResourcesFromStrategy(resIDs);
			if (ret != SUCCESS_X) {
				Error("get resources from strategy failed:{}", getErrMsg(ret));
				return ret;
			}

			//保存策略名与策略信息映射
			setName2Info(request->desc().name(), info);

			//保存测点名与策略名映射
			setRes2Name(resIDs, request->desc().name());

			return SUCCESS_X;
		}

		int StrategyInterpreteC02::DelStrategy(const StrategyNames* request) {
			int ret = 0;
			std::vector<std::string> resIDs;
			std::shared_ptr<StrategyInfoC02> info;
			int size = request->names_size();

			for (int i = 0; i < size; ++i) {
				//删除策略名与策略信息映射
				delName2Info(request->names(i), info);

				if (info) {
					//获取策略条件中的测点名称
					ret = info->GetResourcesFromStrategy(resIDs);
					if (ret != SUCCESS_X) {
						Error("get resources from strategy failed:{}", getErrMsg(ret));
						return ret;
					}

					//删除测点名与策略名映射
					delRes2Name(resIDs, request->names(i));
				}
			}

			return SUCCESS_X;
		}

		int StrategyInterpreteC02::RunStrategy(const std::string &name, int hms, const ActionCallBack &cb) {
			//根据策略名获取策略信息
			std::shared_ptr<StrategyInfoC02> info;
			getName2Info(name, info);

			//运行策略
			if (info) return info->Run(hms, cb);

			//没找到要运行的策略
			return NOT_EXIST_ERROR;
		}

		int StrategyInterpreteC02::GetStrategyTriggerdBySpot(const std::vector<std::string> &resIDs, std::vector<std::string> &names) {
			//根据测点名获取策略名
			std::unordered_map<std::string, bool> uniqNames;
			getRes2Name(resIDs, uniqNames);

			//返回对应策略信息非空的策略名
			names.clear();
			std::shared_ptr<StrategyInfoC02> info;
			for (auto & it : uniqNames) {
				getName2Info(it.first, info);
				if (info) {
					names.emplace_back(it.first);
				}
			}

			return SUCCESS_X;
		}

		int StrategyInterpreteC02::GetStrategyTriggerdByTime(time_t curTime, std::vector<std::string> &names) {
			names.clear();
			name2InfoLock_.lock_shared();
			for (auto & it : name2Info_) {
				if (it.second) {
					names.emplace_back(it.first);
				}
			}
			name2InfoLock_.unlock_shared();

			return SUCCESS_X;
		}

		void StrategyInterpreteC02::setName2Info(const std::string &name, const std::shared_ptr<StrategyInfoC02> &info) {
			name2InfoLock_.lock();
			name2Info_[name] = info;
			name2InfoLock_.unlock();
		}

		void StrategyInterpreteC02::delName2Info(const std::string &name, std::shared_ptr<StrategyInfoC02> &info) {
			name2InfoLock_.lock();
			auto it = name2Info_.find(name);
			if (it != name2Info_.end()) {
				info = it->second;
				name2Info_.erase(it);
			} else {
				info = nullptr;
			}
			name2InfoLock_.unlock();
		}

		void StrategyInterpreteC02::getName2Info(const std::string &name, std::shared_ptr<StrategyInfoC02> &info) {
			name2InfoLock_.lock_shared();
			auto it = name2Info_.find(name);
			if (it != name2Info_.end()) {
				info = it->second;
			} else {
				info = nullptr;
			}
			name2InfoLock_.unlock_shared();
		}

		void StrategyInterpreteC02::setRes2Name(const std::vector<std::string> &resIDs, const std::string &name) {
			res2NameLock_.lock();
			for (auto & resID : resIDs) {
				auto it = res2Name_.find(resID);
				if (it == res2Name_.end()) {
					res2Name_.emplace(resID, std::unordered_map<std::string, bool>());
					res2Name_[resID].emplace(name, true);
				} else {
					it->second.emplace(name, true);
				}
			}
			res2NameLock_.unlock();
		}

		void StrategyInterpreteC02::delRes2Name(const std::vector<std::string> &resIDs, const std::string &name) {
			res2NameLock_.lock();
			for (auto & resID : resIDs) {
				auto it = res2Name_.find(resID);
				if (it != res2Name_.end()) {
					it->second.erase(name);
				}
			}
			res2NameLock_.unlock();
		}

		void StrategyInterpreteC02::getRes2Name(const std::vector<std::string> &resIDs, std::unordered_map<std::string, bool> &uniqNames) {
			uniqNames.clear();
			res2NameLock_.lock_shared();
			for (auto & resID : resIDs) {
				auto it = res2Name_.find(resID);
				if (it != res2Name_.end()) {
					for (auto & it2 : it->second) {
						uniqNames.emplace(it2.first, true);
					}
				}
			}
			res2NameLock_.unlock_shared();
		}

	} // namespace xboard
} // namespace xbrother

