#include "internal/app/north/north_app.h"
#include "internal/app/north/north_datatransit_impl.h"
#include "internal/app/north/north_option_db_helper.h"

#include "internal/appmgr/app_manager.h"
#include "internal/pkg/util/valuetrans.h"
#include "internal/pkg/proto/common/common.pb.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

#include "internal/pkg/env/env.h"
#include "configs/config_json.h"

using internal::pkg::proto::north::XnorthOption;
using internal::pkg::proto::common::PushValueReq;

namespace xbrother {
	namespace xboard {

		NorthApp * NorthApp::g_pNorthApp = new NorthApp;

		NorthApp::NorthApp() :
			isStarted(false),
			collectApp_(nullptr) {
		}

		NorthApp::~NorthApp() {
		}

		NorthApp * NorthApp::GetInstance() {
			return g_pNorthApp;
		}

		int NorthApp::Init(IAppContext * context) {
			int ret = 0;
			if (context == nullptr) {
				Error("context is null");
				return PARAMS_ERROR;
			}

			//根据环境配置组合生成north服务配置
			AppManager * appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast AppManager failed");
				return PARAMS_ERROR;
			}
			AppConf * appConf = appmgr->GetAppConfByName("north");
			if (!appConf) {
				Error("GetAppConfByName north return null");
				return PARAMS_ERROR;
			}
			xbrother::EnvVar::GetInstance()->CombineConf<NorthConf>(appConf->conf, north_json, cfg_);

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

			//订阅上游处理器的测点和事件队列
			ret = processApp_->Subscribe(&cfg_->subscribe.valueQueue, valueQueue_);
			if (ret != SUCCESS_X) {
				Error("Subscribe queue:{} failed:{}", cfg_->subscribe.valueQueue.queue, getErrMsg(ret));
				return ret;
			}
			//ret = processApp_->Subscribe(cfg_->subscribe.eventQueue, eventQueue_);
			//if (ret != SUCCESS_X) {
			//	Error("Subscribe queue:{} failed:{}", cfg_->subscribe.eventQueue.queue, getErrMsg(ret));
			//	return ret;
			//}

			//获取上游的采集业务
			app = appmgr->GetAppByName("collect");
			if (app == nullptr) {
				Error("GetAppByName collect failed:{}", getErrMsg(APP_START_ERROR));
				return APP_START_ERROR;
			}
			collectApp_ = dynamic_cast<ISouthPlatform*>(app.get());
			if (collectApp_ == nullptr) {
				Error("dynamic_cast ISouthPlatform failed:{}", getErrMsg(APP_START_ERROR));
				return APP_START_ERROR;
			}

			//初始化北向代理插件管理器
			pluginMgr_ = std::make_shared<NorthPluginManager>();
			if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
							cfg_->plugin_manager.norths,
							cfg_->plugin_manager.protocol_path,
							cfg_->plugin_manager.plugin_path))) {
				Error("north plugin manager init failed:{}", getErrMsg(ret));
				return PLUGIN_INIT_ERROR;
			}
			Info("north plugin manager init success");

			//初始化北向选项数据库管理器
			if (SUCCESS_X != (ret = NorthOptionDBHelper::GetInstance()->Init(&cfg_->optionDB))) {
				Error("north option db helper init failed:{}", getErrMsg(ret));
				return ret;
			}
			Info("north option db helper init success");

			return SUCCESS_X;
		}

		int NorthApp::Start() {
			int ret = 0;
			if (!isStarted) {
				//创建所有的北向代理，启动北向连接
				ret = createNorths();
				if (ret != SUCCESS_X) {
					Error("createNorths failed");
					return ret;
				}

				//启动数据推送线程池
				northPushThreadPoolStatus_ = true;
				northPushThreadPool_.reserve(cfg_->threadPool.maxThreadNumber);
				for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
					northPushThreadPool_.emplace_back(&NorthApp::pushFunc, this, i);
				}

				//启动推送失败重试线程
				pushFailRetryThreadStatus_ = true;
				pushFailRetryThread_ = std::thread(&NorthApp::pushRetryFunc, this);

				Info("north app started success");
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int NorthApp::Stop() {
			if (isStarted) {
				//释放推送失败重试线程
				pushFailRetryThreadStatus_ = false;
				pushFailRetryThread_.join();

				//释放数据推送线程
				northPushThreadPoolStatus_ = false;
				for (auto & t : northPushThreadPool_) {
					t.join();
				}

				//释放掉所有的北向代理
				int ret = destroyNorths();
				if (ret != SUCCESS_X) {
					Error("destroyNorths failed");
					return ret;
				}

				Info("north app stopped success");
				isStarted = false;
			}

			return SUCCESS_X;
		}

		std::string NorthApp::GetName() {
			return "north";
		}

		std::string NorthApp::GetVersion() {
			return "0.0.1";
		}

		int NorthApp::GetXnorthList(const Empty* request, XnorthConfigList* response) {
			//获取北向选项数据库所有数据
			std::unordered_map<std::string, XnorthOption> options;
			int ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->GetAllOption(options);
			if (ret != SUCCESS_X) {
				Error("GetAllOption failed:{}", getErrMsg(ret));
				return ret;
			}

			//返回结果
			for (auto & it : options) {
				XnorthConfig * config = response->add_configs();
				config->set_id(it.first);
				config->set_name("-");
				config->set_template_uri("xbroker/xnorth/xnorth_xbt");
				config->mutable_payload()->CopyFrom(it.second);
			}

			return SUCCESS_X;
		}

		int NorthApp::PostXnorth(const XnorthConfig* request, XnorthConfig* response) {
			//根据协议类型找到北向代理配置
			int ret = 0;
			NorthorConf * conf = pluginMgr_->GetNorthorConfByProtocolName(request->payload().protocol());
			if (conf == nullptr) {
				Error("GetNorthorConfByProtocolName protocol:{} failed:{}",
						request->payload().protocol(), getErrMsg(ret));
				return PARAMS_ERROR;
			}

			//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
			std::shared_ptr<Northor> northor = findNorthByName(conf->name);
			if (northor == nullptr) {
				//创建北向代理
				northor = std::make_shared<Northor>();
				ret = pluginMgr_->CreateNorth(conf->name, northor);
				if (ret != SUCCESS_X) {
					Error("create northor name:{} failed:{}", conf->name, getErrMsg(ret));
					return ret;
				}
				Info("create northor name:{} success", conf->name);

				//初始化北向代理
				ret = initNorth(northor, conf);
				if (ret != SUCCESS_X) {
					Error("init northor name:{} failed:{}", conf->name, getErrMsg(ret));
					return ret;
				}
				Info("init northor name:{} success", conf->name);

				//管理北向代理，通知推送线程更新北向代理列表
				setNorthByName(conf->name, northor);
				setNorthUpdateFlag(true);
			}

			//北向代理添加代理选项并自动启动推送
			ret = northor->AddOption(request->payload());
			if (ret != SUCCESS_X) {
				Error("add northor option id:{} failed:{}", request->id(), getErrMsg(ret));
				return ret;
			}
			Info("add northor option id:{} success", request->id());

			//存储代理选项
			ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(request->id(), request->payload());
			if (ret != SUCCESS_X) {
				Error("store northor option id:{} failed:{}", request->id(), getErrMsg(ret));
				return ret;
			}
			Info("store northor option id:{} success", request->id());

			//返回结果
			response->New()->CopyFrom(*request);
			return SUCCESS_X;
		}

		int NorthApp::GetValue(const ResourceIDs* request, PullValueResp* response) {
			//构造参数
			int size = request->resource_id_size();
			std::vector<std::string> ids(size);
			for (int i = 0; i < size; ++i) {
				ids[i] = request->resource_id(i);
			}

			//调用接口
			std::vector<SpotValue> svs;
			int ret = GetValue(ids, svs);
			if (ret != SUCCESS_X) {
				Error("GetValue failed:{}", getErrMsg(ret));
				return ret;
			}

			//构造返回结果
			for (auto & value : svs) {
				SpotValue_Agent2Proto(value, response->add_spots());
			}

			return SUCCESS_X;
		}

		int NorthApp::GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
			return collectApp_->PullValue(ids, values);
		}

		int NorthApp::Control(const PostControlReq* request, Empty* response) {
			//调用接口
			int ret = Control(request->resource_id(), request->value());
			if (ret != SUCCESS_X) {
				Error("Control failed:{}", getErrMsg(ret));
				return ret;
			}

			return SUCCESS_X;
		}

		int NorthApp::Control(const std::string &spot_id, const std::string &value) {
			return collectApp_->Control(spot_id, value);
		}

		int NorthApp::createNorths() {
			//获取北向选项数据库所有数据
			std::unordered_map<std::string, XnorthOption> options;
			int ret = NorthOptionDBHelper::GetInstance()->GetOptionDB()->GetAllOption(options);
			if (ret != SUCCESS_X) {
				Error("GetAllOption failed:{}", getErrMsg(ret));
				return ret;
			}
			Info("get all northor option from optionDB success");

			//遍历北向代理选项列表
			std::shared_ptr<Northor> northor;
			NorthorConf * conf = nullptr;
			for (auto & it : options) {
				//根据协议类型找到北向代理配置
				conf = pluginMgr_->GetNorthorConfByProtocolName(it.second.protocol());
				if (conf == nullptr) {
					Error("GetNorthorConfByProtocolName protocol:{} failed:{}",
							it.second.protocol(), getErrMsg(ret));
					return PARAMS_ERROR;
				}

				//创建北向代理
				northor = std::make_shared<Northor>();
				ret = pluginMgr_->CreateNorth(conf->name, northor);
				if (ret != SUCCESS_X) {
					Error("create northor name:{} failed:{}", conf->name, getErrMsg(ret));
					return ret;
				}
				Info("create northor name:{} success", conf->name);

				//初始化北向代理
				ret = initNorth(northor, conf);
				if (ret != SUCCESS_X) {
					Error("init northor name:{} failed:{}", conf->name, getErrMsg(ret));
					return ret;
				}
				Info("init northor name:{} success", conf->name);

				//管理北向代理
				setNorthByName(conf->name, northor);

				//北向代理添加代理选项并自动启动推送
				ret = northor->AddOption(it.second);
				if (ret != SUCCESS_X) {
					Error("add northor option id:{} failed:{}", it.first, getErrMsg(ret));
					return ret;
				}
				Info("add northor option id:{} success", it.first);
			}

			//通知推送线程更新北向代理列表
			setNorthUpdateFlag(true);
			return SUCCESS_X;
		}

		int NorthApp::destroyNorths() {
			int ret1 = 0;
			int ret2 = 0;
			std::shared_lock<std::shared_mutex> lock(nameToNorthLock_);
			for (auto & nn : nameToNorth_) {
				ret2 = nn.second->FreeNorth(); //释放掉北向代理
				if (ret2 != SUCCESS_X) {
					ret1 = ret2;
					Error("free northor northName:{} failed:{}", nn.first, getErrMsg(ret2));
				} else {
					Info("free northor northName:{} success", nn.first);
				}
			}

			return ret1;
		}

		int NorthApp::initNorth(const std::shared_ptr<Northor> &northor, const NorthorConf * conf) {
			//创建数据中转站并初始化
			INorthPlatform * pl;
			if (conf->path == "local") {
				NorthDataTransitLocal * dt = NorthDataTransitLocal::Instance();
				dt->Init(this, &(cfg_->datatransit));
				pl = dt;
#ifdef GRPC
			} else if (conf->path == "remote") {
				NorthDataTransitRemote * dt = NorthDataTransitRemote::Instance();
				dt->Init(this, &(cfg_->datatransit));
				pl = dt;
#endif
			} else {
				Error("create path:{} datatransit failed:path is not local or remote", conf->path);
				return PARAMS_ERROR;
			}

			//初始化北向代理
			int ret = northor->InitNorth(pl);
			if (ret != SUCCESS_X) {
				Error("InitNorth northName:{} failed:{}", conf->name, getErrMsg(ret));
			} else {
				Info("InitNorth northName:{} success", conf->name);
			}
			return ret;
		}

		std::shared_ptr<Northor> NorthApp::findNorthByName(const std::string &northName) {
			std::shared_lock<std::shared_mutex> lock(nameToNorthLock_);
			auto nn = nameToNorth_.find(northName);
			if (nn != nameToNorth_.end()) {
				return nn->second;
			}
			return nullptr;
		}

		void NorthApp::setNorthByName(const std::string &northName, const std::shared_ptr<Northor> &northor) {
			nameToNorthLock_.lock();
			nameToNorth_[northName] = northor;
			nameToNorthLock_.unlock();
		}

		void NorthApp::getAllNorth(std::vector<std::string> &northNames, std::vector<std::shared_ptr<Northor>> &northors) {
			int i = 0;
			nameToNorthLock_.lock_shared();
			northNames.resize(nameToNorth_.size());
			northors.resize(nameToNorth_.size());
			for (auto & nn : nameToNorth_) {
				northNames[i] = nn.first;
				northors[i++] = nn.second;
			}
			nameToNorthLock_.unlock_shared();
		}

		void NorthApp::setNorthUpdateFlag(bool flag) {
			//atomic<T>禁止拷贝构造函数和拷贝赋值函数，只能用deque，参考链接如下：
			//https://stackoverflow.com/questions/13193484/how-to-declare-a-vector-of-atomic-in-c
			if (northUpdateFlag_.empty()) {
				for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
					northUpdateFlag_.emplace_back(flag);
				}
			} else {
				for (int i = 0; i < cfg_->threadPool.maxThreadNumber; ++i) {
					northUpdateFlag_[i] = flag;
				}
			}
		}

		void NorthApp::pushFunc(int threadNum) {
			int ret = 0;
			bool hasValue, hasEvent = false;
			std::string data;
			PushValueReq request;

#ifdef PUSHDIRECT
			uintptr_t bvPtr;
			uintptr_t svsPtr;
#else
			int size = 0;
			SpotValue boardInfo;
			std::vector<SpotValue> spotValues;
#endif

			//北向代理变更少，主要是工程实施阶段增删改，所以读多写少
			//采用COW技术，每个线程冗余一份北向代理列表，减少互斥锁影响
			int northorSum = 0;
			std::vector<std::string> northNames;
			std::vector<std::shared_ptr<Northor>> northors;

			Info("north push thread {} started success", threadNum);
			while (northPushThreadPoolStatus_) {
				//有北向代理增删，更新内存中北向代理列表
				//务必保证nameToNorth_维护的北向代理与实际情况一致
				if (northUpdateFlag_[threadNum]) {
					getAllNorth(northNames, northors);
					northorSum = northNames.size();
					northUpdateFlag_[threadNum] = false;
					Info("north push thread {} update all northors success", threadNum);
				}

#ifdef PUSHDIRECT
				pushLock_.lock();
				if (valueQueue_->Size() >= 2) {
					valueQueue_->Pop(bvPtr);
					valueQueue_->Pop(svsPtr);
					hasValue = true;
				} else {
					bvPtr = svsPtr = 0;
					hasValue = false;
				}
				pushLock_.unlock();

				SpotValue *bv = (SpotValue*)bvPtr;
				std::vector<SpotValue> *svs = (std::vector<SpotValue>*)svsPtr;
#else
				hasValue = valueQueue_->Pop(data);
#endif

				if (northorSum && hasValue) {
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

					//给每个北向代理推送数据
					for (int i = 0; i < northorSum; ++i) {
						//如果失败队列有数据，优先失败队列
						if (!pushValueFailQueue_.empty()) {
#ifdef PUSHDIRECT
							SpotValue_Agent2Proto(*bv, request.mutable_board());
							for (auto & value : *svs) {
								SpotValue_Agent2Proto(value, request.add_spots());
							}
							request.SerializeToString(&data);
							pushValueFailQueue_.push_back(northNames[i] + "|" + data);
#else
							pushValueFailQueue_.push_back(northNames[i] + "|" + data);
#endif
							continue;
						}

						//失败队列没数据，直接推送给北向代理
#ifdef PUSHDIRECT
						ret = northors[i]->PushValue(*bv, *svs);
#else
						ret = northors[i]->PushValue(boardInfo, spotValues);
#endif
						if (ret != SUCCESS_X) {
							Error("push value to northor:{} failed:{}", northNames[i], getErrMsg(ret));

							//推送失败，如果配置断点续传则入失败队列，否则丢弃
							if (northors[i]->IsBreakResume()) {
#ifdef PUSHDIRECT
								SpotValue_Agent2Proto(*bv, request.mutable_board());
								for (auto & value : *svs) {
									SpotValue_Agent2Proto(value, request.add_spots());
								}
								request.SerializeToString(&data);
								pushValueFailQueue_.push_back(northNames[i] + "|" + data);
#else
								pushValueFailQueue_.push_back(northNames[i] + "|" + data);
#endif
							}
						}
					}
				}

#ifdef PUSHDIRECT
				if (bv) delete bv;
				if (svs) delete svs;
#endif
				//hasEvent = eventQueue_->Pop(data);
				//if (hasEvent) {//如果事件队列有数据
				//	std::lock_guard<std::mutex> lock(nameToNorthLock_);
				//	for (auto & nn : nameToNorth_) {
				//	}
				//}

				if (!hasValue && !hasEvent) {//队列没数据则休眠
					//Info("north push thread {} has no data to consume, waiting for queue data...", threadNum);
					std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->subscribe.sleepInterval));
				}
			}
			Info("north push thread {} stopped success", threadNum);
		}

		void NorthApp::pushRetryFunc() {
			int size, ret = 0;
			std::size_t found = 0;
			bool retrySuccess = false;
			std::string streamData, northName, data;
			std::shared_ptr<Northor> north;
			PushValueReq request;
			SpotValue boardInfo;
			std::vector<SpotValue> spotValues;
			stxxl::sequence<std::string, 4096>::stream stream = pushValueFailQueue_.get_stream();

			Info("north push retry thread started success");
			while (pushFailRetryThreadStatus_) {
				if (stream.empty()) {//没有推送失败数据则休眠
					//Info("north push retry thread has no data to consume, waiting for queue data...");
					std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->subscribe.sleepInterval));
					continue;
				}

				retrySuccess = true;
				streamData = *stream;
				found = streamData.find("|");
				if (found != std::string::npos) {//拿到北向代理名和推送数据，数据非法则丢弃
					northName = streamData.substr(0, found);
					data = streamData.substr(found+1);

					north = findNorthByName(northName);
					if (north == nullptr) {//北向代理释放，不再重试，数据丢弃
						Error("northor:{} is not exist for push retry", northName);
					} else {
						if (!request.ParseFromString(data)) {//解析失败，数据丢弃
							Error("ParseFromString failed");
						} else {
							SpotValue_Proto2Agent(request.board(), &boardInfo);
							size = request.spots_size();
							spotValues.resize(size);
							for (int i = 0; i < size; ++i) {
								SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
							}

							ret = north->PushValue(boardInfo, spotValues);
							if (ret != SUCCESS_X) {//重推失败，不从队列删除
								Error("push retry to northor:{} failed:{}", northName, getErrMsg(ret));
								retrySuccess = false;
							}
						}
					}
				}

				if (retrySuccess) {//推送成功或非法数据则从队列删除
					pushValueFailQueue_.pop_back();
					++stream;
				} else {//重推失败则休眠
					Info("north push retry thread push value failed, waiting for queue data...");
					std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->subscribe.sleepInterval));
				}
			}
			Info("north push retry thread stopped success");
		}

		IApp * CreateApp() {
			return NorthApp::GetInstance();
		}

	} //namespace xboard
} //namespace xbrother
