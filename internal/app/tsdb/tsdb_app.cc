#include <sys/vfs.h>

#include "internal/app/tsdb/tsdb_app.h"
#include "internal/appmgr/app_manager.h"
#include "internal/app/tsdb/tsdb_engine_helper.h"
#include "internal/app/tsdb/tsdb_conf_db_helper.h"

#include "internal/pkg/broker/broker.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/util/valuetrans.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"
#include "pkg/util/os/mount.h"
#include "pkg/util/time/x_format.h"

using internal::pkg::proto::tsdb::ID2Values;
using internal::pkg::proto::tsdb::SnapValues;
using internal::pkg::proto::tsdb::SnapValue;
using internal::pkg::proto::common::PushValueReq;

namespace xbrother {
	namespace xboard {

		TsdbApp * TsdbApp::g_pTsdbApp = new TsdbApp;

		TsdbApp::TsdbApp() :
			isStarted(false),
			startTimeStamp_(time(nullptr)) {
		}

		TsdbApp::~TsdbApp() {
		}

		TsdbApp * TsdbApp::GetInstance() {
			return g_pTsdbApp;
		}

		int TsdbApp::Init(IAppContext * context) {
			int ret = 0;
			if (context == nullptr) {
				Error("context is null");
				return PARAMS_ERROR;
			}

			//解析TSDB服务配置文件
			cfg_ = std::make_shared<TsdbConf>();
			AppManager * appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast AppManager failed");
				return PARAMS_ERROR;
			}
			AppConf * appConf = appmgr->GetAppConfByName("tsdb");
			if (!appConf) {
				Error("GetAppConfByName tsdb return null");
				return PARAMS_ERROR;
			}
			xpack::json::decode_file(appConf->conf, *cfg_);

			//判断是否插入TF卡，并获取挂载目录
			if (!getMountDir(cfg_->storageDefault.staticConf.persistenceDevice, mountPath_)) {
				Error("no TF card");
				return NOT_EXIST_ERROR;
			}
			Info("getMountDir {} mount to {}", cfg_->storageDefault.staticConf.persistenceDevice, mountPath_);

			//获取上游的处理器
			auto app = appmgr->GetAppByName("process");
			if (app == nullptr) {
				Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
				return APP_START_ERROR;
			}
			IBroker * processApp_ = dynamic_cast<IBroker*>(app.get());
			if (processApp_ == nullptr) {
				Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
				return APP_START_ERROR;
			}

			//订阅上游处理器的测点队列
			ret = processApp_->Subscribe(&cfg_->subscribe.valueQueue, valueQueue_);
			if (ret != SUCCESS_X) {
				Error("Subscribe queue:{} failed:{}", cfg_->subscribe.valueQueue.queue, getErrMsg(ret));
				return ret;
			}

			//初始化TSDB配置数据库管理器
			if (SUCCESS_X != (ret = TsdbConfDBHelper::GetInstance()->Init(&cfg_->confDB))) {
				Error("tsdb conf db helper init failed:{}", getErrMsg(ret));
				return ret;
			}
			Info("tsdb conf db helper init success");

			//获取存储动态配置
			StorageDynamicConf dynamicConf;
			ret = getTsdbConfigFromDbOrDefault(dynamicConf);
			if (ret != SUCCESS_X) {
				Error("getTsdbConfigFromDbOrDefault failed:{}", getErrMsg(ret));
				return ret;
			}

			//初始化TSDB存储引擎
			if (SUCCESS_X != (ret = TsdbEngineHelper::GetInstance()->Init(
							&cfg_->storageDefault.staticConf,
							&dynamicConf,
							&cfg_->tsdbEngine))) {
				Error("TsdbEngineHelper init failed:{}", getErrMsg(ret));
				return ret;
			}
			Info("tsdb engine init success");

			return SUCCESS_X;
		}

		int TsdbApp::Start() {
			if (!isStarted) {
				//启动数据存储线程池
				setTsdbUpdateFlag(true);
				storageThreadPoolStatus_ = true;
				storageThreadPool_.reserve(cfg_->threadPool.maxThreadNumber);
				for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
					storageThreadPool_.emplace_back(&TsdbApp::storageFunc, this, i);
				}

				Info("tsdb app started success");
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int TsdbApp::Stop() {
			if (isStarted) {
				//释放数据存储线程
				storageThreadPoolStatus_ = false;
				for (auto & t : storageThreadPool_) {
					t.join();
				}

				Info("tsdb app stopped success");
				isStarted = false;
			}

			return SUCCESS_X;
		}

		std::string TsdbApp::GetName() {
			return "tsdb";
		}

		std::string TsdbApp::GetVersion() {
			return "0.0.1";
		}

		int TsdbApp::GetHistoryData(const GetHistoryDataReq* request, GetHistoryDataResp* response) {
			//只允许查询若干天内的时序数据
			int ret = 0;
			if (request->begin() > request->end() || request->end() - request->begin() >
					uint64_t(cfg_->storageDefault.staticConf.maxSearchTimeLength) * 24 * 60 * 60) {
				Error("params begin:{} end:{} is out of limit", request->begin(), request->end());
				return PARAMS_ERROR;
			}

			//只允许查询若干个以内测点的时序数据
			int size = request->resource_id_size();
			if (size > cfg_->storageDefault.staticConf.maxSearchPointCount) {
				Error("params resource_id size:{} is out of limit", size);
				return PARAMS_ERROR;
			}

			//请求的测点列表
			std::vector<std::string> resource_list(size);
			for (int i = 0; i < size; ++i) {
				resource_list.emplace_back(request->resource_id(i));
			}

			//获取时序数据
			std::unordered_map<std::string, std::vector<SpotValue>> res2values;
			ret = TsdbEngineHelper::GetInstance()->GetTsdbEngine()->Search(
					resource_list, request->begin(), request->end(), res2values);
			if (ret != SUCCESS_X) {
				Error("TsdbEngine Search failed:{}", getErrMsg(ret));
				return ret;
			}

			//返回结果
			for (auto & it : res2values) {
				SnapValues snapValues;
				for (auto & spotvalue : it.second) {
					SnapValue * value = snapValues.add_values();
					value->set_time(util::UnixTime2Str(spotvalue.timestamp, "%Y-%m-%d %H:%M:%S"));
					value->set_val_snap(spotvalue.value);
				}
				ID2Values * data = response->add_data();
				std::string id = it.first;
				(*data->mutable_id2values())[id] = snapValues;
			}

			return SUCCESS_X;
		}

		int TsdbApp::GetTsdbConfig(const Empty* request, GetTsdbConfigResp* response) {
			//获取磁盘信息
			struct statfs diskInfo;
			int ret = statfs(mountPath_.c_str(), &diskInfo);
			if (ret == -1) {
				Error("statfs {} failed:{}", mountPath_, strerror(errno));
				return UNKNOW_ERROR;
			}

			//获取整体和空闲空间，等同df第二列和第四列
			uint64_t totalSpace = diskInfo.f_bsize * diskInfo.f_blocks / 1048576;
			uint64_t freeSpace = diskInfo.f_bsize * diskInfo.f_bfree / 1048576;

			//tf_volume和use_volume单位M
			response->set_tf_volume(totalSpace);
			response->set_use_volume(totalSpace - freeSpace);

			//获取存储动态配置
			StorageDynamicConf dynamicConf;
			ret = getTsdbConfigFromDbOrDefault(dynamicConf);
			if (ret != SUCCESS_X) {
				Error("getTsdbConfigFromDbOrDefault failed:{}", getErrMsg(ret));
				return ret;
			}

			//与前端协商参数
			response->set_period(dynamicConf.spotTimeInterval / 60);
			response->set_storage_time(dynamicConf.maxPersistenceTime);
			response->set_storage_switch(dynamicConf.storage ? 1 : 0);

			return SUCCESS_X;
		}

		int TsdbApp::PostTsdbConfig(const PostTsdbConfigReq* request, Empty* response) {
			//与前端协商参数
			StorageDynamicConf dynamicConf;
			dynamicConf.spotTimeInterval = request->period() * 60;
			dynamicConf.maxPersistenceTime = request->storage_time();
			dynamicConf.storage = request->storage_switch() != 0;

			//设置TSDB配置数据库
			int ret = TsdbConfDBHelper::GetInstance()->GetConfDB()->UpdateConf(dynamicConf);
			if (ret != SUCCESS_X) {
				Error("UpdateConf failed:{}", getErrMsg(ret));
				return ret;
			}

			//TSDB存储引擎更新存储配置
			ret = TsdbEngineHelper::GetInstance()->GetTsdbEngine()->UpdateTsdbConfig(&dynamicConf);
			if (ret != SUCCESS_X) {
				Error("TsdbEngine UpdateTsdbConfig failed:{}", getErrMsg(ret));
				return ret;
			}

			//通知数据存储线程更新TSDB配置
			setTsdbUpdateFlag(true);

			return SUCCESS_X;
		}

		int TsdbApp::getTsdbConfigFromDbOrDefault(StorageDynamicConf &dynamicConf) {
			//TSDB配置数据库有数据则反序列化，否则使用默认配置
			int ret = TsdbConfDBHelper::GetInstance()->GetConfDB()->GetConf(dynamicConf);
			if (ret == NOT_EXIST_ERROR) {
				dynamicConf.spotTimeInterval = cfg_->storageDefault.dynamicConf.spotTimeInterval;
				dynamicConf.maxPersistenceTime = cfg_->storageDefault.dynamicConf.maxPersistenceTime;
				dynamicConf.storage = cfg_->storageDefault.dynamicConf.storage;
				ret = SUCCESS_X;
			}
			return ret;
		}

		void TsdbApp::storageFunc(int threadNum) {
			int size, ret = 0;
			std::string data;
			bool hasValue, hasEvent = false;
			PushValueReq request;
			SpotValue boardInfo;
			std::vector<SpotValue> spotValues;

			//存储配置变更少，主要是工程实施阶段修改，所以读多写少
			//采用COW技术，每个线程冗余一份存储配置，减少互斥锁影响
			StorageDynamicConf dynamicConf;

			Info("tsdb storage thread {} started success", threadNum);
			while (storageThreadPoolStatus_) {
				//存储配置修改时，更新内存中存储配置
				if (tsdbUpdateFlag_[threadNum]) {
					ret = getTsdbConfigFromDbOrDefault(dynamicConf);
					if (ret == SUCCESS_X) {
						tsdbUpdateFlag_[threadNum] = false;
						Info("tsdb storage thread {} update configure success", threadNum);
					}
				}

				//如果测点队列有数据，且需要持久化存储
				hasValue = valueQueue_->Pop(data);
				if (hasValue && dynamicConf.storage) {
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
						//满足存储策略才落地，不满足则将测点ID置空
						if (!isStoragePolicySatisfy(spotValues[i], dynamicConf)) {
							spotValues[i].resource_id = "";
						}
					}

					//存储数据，传参有无效数据需判断测点ID是否为空，失败则丢弃
					ret = TsdbEngineHelper::GetInstance()->GetTsdbEngine()->Insert(spotValues);
					if (ret != SUCCESS_X) {
						Error("TsdbEngine Insert failed:{}", getErrMsg(ret));
						continue;
					}
				}

				//hasEvent = eventQueue_->Pop(data);
				//if (hasEvent) {//如果事件队列有数据
				//	std::lock_guard<std::mutex> lock(nameToNorthLock_);
				//	for (auto & nn : nameToNorth_) {
				//	}
				//}

				if (!hasValue && !hasEvent) {//队列没数据则休眠
					//Info("storage thread {} has no data to consume, waiting for queue data...", threadNum);
					std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->subscribe.sleepInterval));
				}
			}
			Info("tsdb storage thread {} stopped success", threadNum);
		}

		void TsdbApp::setTsdbUpdateFlag(bool flag) {
			//atomic<T>禁止拷贝构造函数和拷贝赋值函数，只能用deque，参考链接如下：
			//https://stackoverflow.com/questions/13193484/how-to-declare-a-vector-of-atomic-in-c
			if (tsdbUpdateFlag_.empty()) {
				for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
					tsdbUpdateFlag_.emplace_back(flag);
				}
			} else {
				for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
					tsdbUpdateFlag_[i] = flag;
				}
			}
		}

		bool TsdbApp::isStoragePolicySatisfy(const SpotValue &sv, const StorageDynamicConf &dynamicConf) {
			//采用间隔存储策略，即下一条数据时间戳必须大于当前数据时间戳一定值才会存储
			std::lock_guard<std::mutex> lock(res2TimeLock_);
			auto it = res2Time_.find(sv.resource_id);
			if (it != res2Time_.end() && sv.timestamp < startTimeStamp_ + it->second + dynamicConf.spotTimeInterval) {
				return false;
			}
			res2Time_[sv.resource_id] = uint32_t(sv.timestamp - startTimeStamp_);
			return true;
		}

		IApp * CreateApp() {
			return TsdbApp::GetInstance();
		}

	} //namespace xboard
} //namespace xbrother
