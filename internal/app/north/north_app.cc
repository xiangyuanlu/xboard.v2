#include "internal/app/north/north_app.h"
#include "internal/app/north/north_datatransit_impl.h"

#include "internal/appmgr/app_manager.h"
#include "internal/pkg/util/valuetrans.h"
#include "internal/pkg/proto/common/common.pb.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using google::protobuf::util::MessageToJsonString;
using google::protobuf::util::JsonStringToMessage;
using google::protobuf::stringpiece_internal::StringPiece;
using internal::pkg::proto::north::XnorthOption;
using internal::pkg::proto::common::PushValueReq;

namespace xbrother {
	namespace xboard {

		NorthApp * NorthApp::g_pNorthApp = new NorthApp;

		NorthApp::NorthApp() :
			isStarted(false),
			north_main_thread_status_(false),
			processApp_(nullptr),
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

			//解析北向服务配置文件
			cfg_ = std::make_shared<NorthConf>();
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
			xpack::json::decode_file(appConf->conf, *cfg_);

			//获取上游的处理器
			auto app = appmgr->GetAppByName("process");
			if (app == nullptr) {
				Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
				return APP_START_ERROR;
			}
			processApp_ = dynamic_cast<IBroker*>(app.get());
			if (processApp_ == nullptr) {
				Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
				return APP_START_ERROR;
			}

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

			//初始化北向DB管理器
			dbMgr_ = std::make_shared<NorthDBManager>();
			if (!dbMgr_ || SUCCESS_X != (ret = dbMgr_->Init(cfg_->mdbx.path))) {
				Error("north db manager init failed:{}", getErrMsg(ret));
				return DB_INIT_ERROR;
			}
			Info("north db manager init success");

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

				//订阅上游处理器的测点和事件队列
				std::shared_ptr<IQueue> valueQueue;
				ret = processApp_->Subscribe(&cfg_->subscribe.valueQueue, valueQueue);
				if (ret != SUCCESS_X) {
					Error("Subscribe queue:{} failed:{}", cfg_->subscribe.valueQueue.queue, getErrMsg(ret));
					return ret;
				}
				//std::shared_ptr<IQueue> eventQueue;
				//ret = processApp_->Subscribe(cfg_->subscribe.eventQueue, eventQueue);
				//if (ret != SUCCESS_X) {
				//	Error("Subscribe queue:{} failed:{}", cfg_->subscribe.eventQueue.queue, getErrMsg(ret));
				//	return ret;
				//}

				//数据推送函数
				auto pushFunc = [&] {
					int size, ret = 0;
					std::string data;
					bool hasValue, hasEvent = false;
					SpotValue boardInfo;
					std::vector<SpotValue> spotValues;

					Info("push thread started success");
					while (north_main_thread_status_) {
						hasValue = valueQueue->Pop(data);
						if (hasValue) {//如果测点队列有数据
							//解包队列数据，如果失败丢弃数据
							PushValueReq request;
							if (!request.ParseFromString(data)) {
								Error("ParseFromString failed");
								continue;
							}

							//转成北向代理内部结构
							SpotValue_Proto2Agent(request.board(), &boardInfo);
							size = request.spots_size();
							spotValues.resize(size);
							for (int i = 0; i < size; ++i) {
								SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
							}

							//给每个北向代理推送数据
							std::lock_guard<std::mutex> lock(nameToNorthLock_);
							for (auto & nn : nameToNorth_) {
								ret = nn.second->PushValue(boardInfo, spotValues);
								if (ret != SUCCESS_X) {
									Error("push value to northor:{} failed:{}", nn.first, getErrMsg(ret));

									//推送失败，如果配置断点续传则入失败队列，否则丢弃
								}
							}
						}

						//hasEvent = eventQueue->Pop(data);
						//if (hasEvent) {//如果事件队列有数据
						//	std::lock_guard<std::mutex> lock(nameToNorthLock_);
						//	for (auto & nn : nameToNorth_) {
						//	}
						//}

						if (!hasValue && !hasEvent) {
							std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->subscribe.sleepInterval));
						}
					}
					Info("push thread stopped success");
				};

				//启动数据推送线程
				north_main_thread_status_ = true;
				std::thread tm(pushFunc);
				Info("north app started success");
				north_main_thread_.swap(tm);
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int NorthApp::Stop() {
			if (isStarted) {
				//释放数据推送线程
				north_main_thread_status_ = false;
				north_main_thread_.join();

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
			std::unordered_map<std::string, std::string> kv;
			int ret = dbMgr_->GetAll(DBTAG_OPTION, kv);
			if (ret != SUCCESS_X) {
				Error("GetAll dbTag:{} failed:{}", DBTAG_OPTION, getErrMsg(ret));
				return ret;
			}

			//返回结果
			for (auto & it : kv) {
				XnorthConfig * config = response->add_configs();
				config->set_id(it.first);
				config->set_name("-");
				config->set_template_uri("xbroker/xnorth/xnorth_xbt");
				//北向代理选项反序列化
				JsonStringToMessage(StringPiece(it.second.c_str(), it.second.size()), config->mutable_payload());
			}

			return SUCCESS_X;
		}

		int NorthApp::PostXnorth(const XnorthConfig* request, XnorthConfig* response) {
			//北向代理选项序列化
			std::string optionData;
			MessageToJsonString(request->payload(), &optionData);

			//存储代理选项，选项id为key，选项序列化结果为value
			int ret = dbMgr_->Update(DBTAG_OPTION, request->id(), optionData);
			if (ret != SUCCESS_X) {
				Error("Update option:{} failed:{}", optionData, getErrMsg(ret));
				return ret;
			}
			Info("Update option:{} success", optionData);

			//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
			std::shared_ptr<Northor> northor;
			ret = createNorthIfNotExist(request->payload().protocol(), northor);
			if (ret != SUCCESS_X) {
				Error("createNorthIfNotExist protocol:{} failed:{}",
						request->payload().protocol(), getErrMsg(ret));
				return ret;
			}

			//北向代理添加代理选项并自动启动推送
			ret = northor->AddOption(request->payload());
			if (ret != SUCCESS_X) {
				Error("AddOption option:{} failed:{}", optionData, getErrMsg(ret));
				return ret;
			}
			Info("AddOption option:{} success", optionData);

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
			//获取北向代理选项数据库所有数据
			std::unordered_map<std::string, std::string> kv;
			int ret = dbMgr_->GetAll(DBTAG_OPTION, kv);
			if (ret != SUCCESS_X) {
				Error("GetAll dbTag:{} failed:{}", DBTAG_OPTION, getErrMsg(ret));
				return ret;
			}

			//遍历北向代理选项列表
			XnorthOption option;
			std::shared_ptr<Northor> northor;
			for (auto & it : kv) {
				//北向代理选项反序列化
				JsonStringToMessage(StringPiece(it.second.c_str(), it.second.size()), &option);

				//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
				ret = createNorthIfNotExist(option.protocol(), northor);
				if (ret != SUCCESS_X) {
					Error("createNorthIfNotExist protocol:{} failed:{}",
							option.protocol(), getErrMsg(ret));
					return ret;
				}

				//北向代理添加代理选项并自动启动推送
				ret = northor->AddOption(option);
				if (ret != SUCCESS_X) {
					Error("AddOption option:{} failed:{}", it.second, getErrMsg(ret));
					return ret;
				}
				Info("AddOption option:{} success", it.second);
			}

			return SUCCESS_X;
		}

		int NorthApp::destroyNorths() {
			int ret1 = 0;
			int ret2 = 0;
			std::lock_guard<std::mutex> lock(nameToNorthLock_);
			for (auto & nn : nameToNorth_) {
				ret2 = nn.second->FreeNorth(); //释放掉北向代理
				if (ret2 != SUCCESS_X) {
					ret1 = ret2;
					Error("FreeNorth northName:{} failed:{}", nn.first, getErrMsg(ret2));
				} else {
					Info("FreeNorth northName:{} success", nn.first);
				}
			}

			return ret1;
		}

		int NorthApp::createNorthIfNotExist(const std::string &protocol, std::shared_ptr<Northor> &northor) {
			//根据协议类型确定北向代理名称
			std::string northName;
			int ret = pluginMgr_->GetNorthName(protocol, northName);
			if (ret != SUCCESS_X) {
				Error("GetNorthName protocol:{} failed:{}", protocol, getErrMsg(ret));
				return ret;
			}

			//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
			NorthorConf * conf;
			northor = findNorthByName(northName);
			if (northor == nullptr) {
				//创建北向代理
				northor = std::make_shared<Northor>();
				ret = pluginMgr_->CreateNorth(northName, northor);
				if (ret != SUCCESS_X) {
					Error("CreateNorth northName:{} failed:{}", northName, getErrMsg(ret));
					return ret;
				}
				Info("CreateNorth northName:{} success", northName);

				//根据北向代理名称找到对应的代理配置
				conf = pluginMgr_->GetNorthorConf(northName);
				if (conf == nullptr) {
					Error("GetNorthorConf cannot find NorthorConf of {}", northName);
					return NOT_EXIST_ERROR;
				}

				//初始化北向代理
				ret = initNorth(northor, conf);
				if (ret != SUCCESS_X) {
					Error("initNorth northName:{} failed:{}", northName, getErrMsg(ret));
					return ret;
				}
				Info("initNorth northName:{} success", northName);

				//管理北向代理
				setNorthByName(northName, northor);
			}

			return SUCCESS_X;
		}

		int NorthApp::initNorth(const std::shared_ptr<Northor> &northor, const NorthorConf * conf) {
			//创建数据中转站并初始化
			INorthPlatform * pl;
			if (conf->path == "local") {
				NorthDataTransitLocal * dt = NorthDataTransitLocal::Instance();
				dt->Init(this, &(cfg_->datatransit));
				pl = dt;
			} else if (conf->path == "remote") {
				NorthDataTransitRemote * dt = NorthDataTransitRemote::Instance();
				dt->Init(this, &(cfg_->datatransit));
				pl = dt;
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
			std::lock_guard<std::mutex> lock(nameToNorthLock_);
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

		IApp * CreateApp() {
			return NorthApp::GetInstance();
		}

	} //namespace xboard
} //namespace xbrother
