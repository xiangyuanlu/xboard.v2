#include "internal/app/north/north_app.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"
#include "pkg/util/os/dir.h"

using north::XnorthOption;

namespace xbrother {
	namespace xboard {

		NorthApp * NorthApp::g_pNorthApp = new NorthApp;

		NorthApp::NorthApp() : isStarted(false), processApp_(nullptr) {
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

				Info("north app started success");
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int NorthApp::Stop() {
			if (isStarted) {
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
				config->ID = it.first;
				config->name = "-";
				config->template_uri = "xbroker/xnorth/xnorth_xbt";
				//北向代理选项反序列化
				JsonStringToMessage(StringPiece(it.second.c_str(), it.second.size()), &config->payload);
			}

			return SUCCESS_X;
		}

		int NorthApp::PostXnorth(const XnorthConfig* request, XnorthConfig* response) {
			//北向代理选项序列化
			std::string optionData;
			MessageToJsonString(request->payload(), &optionData);

			//存储代理选项，选项id为key，选项序列化结果为value
			int ret = dbMgr_->Update(DBTAG_OPTION, request->ID(), optionData);
			if (ret != SUCCESS_X) {
				Error("Update option:{} failed:{}", optionData, getErrMsg(ret));
				return ret;
			}
			Info("Update option:{} success", optionData);

			//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
			std::shared_ptr<North> north;
			ret = createNorthIfNotExist(request->payload().protocol(), north);
			if (ret != SUCCESS_X) {
				Error("createNorthIfNotExist protocol:{} failed:{}",
						request->payload().protocol(), getErrMsg(ret));
				return ret;
			}

			//北向代理添加代理选项并自动启动推送
			ret = north->AddOption(request->payload());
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
		
		}

		int NorthApp::GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
		
		}

		int NorthApp::Control(const PostControlReq* request, Empty* response) {
		
		}

		int NorthApp::Control(const std::string &board_id, const std::string &spot_id,
				const std::variant<int64_t, double, std::string> &value) {
		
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
			std::shared_ptr<North> north;
			for (auto & it : kv) {
				//北向代理选项反序列化
				JsonStringToMessage(StringPiece(it.second.c_str(), it.second.size()), &option);

				//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
				ret = createNorthIfNotExist(option.protocol(), north);
				if (ret != SUCCESS_X) {
					Error("createNorthIfNotExist protocol:{} failed:{}",
							option.protocol(), getErrMsg(ret));
					return ret;
				}

				//北向代理添加代理选项并自动启动推送
				ret = north->AddOption(option);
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

		int NorthApp::createNorthIfNotExist(const std::string &protocol, std::shared_ptr<North> &north) {
			//根据协议类型确定北向代理名称
			std::string northName;
			int ret = pluginMgr_->GetNorthName(protocol, northName);
			if (ret != SUCCESS_X) {
				Error("GetNorthName protocol:{} failed:{}", protocol, getErrMsg(ret));
				return ret;
			}

			//如果北向代理未创建，则创建北向代理并初始化，否则返回创建过的北向代理
			NorthConf * conf;
			north = findNorthByName(northName);
			if (north == nullptr) {
				//创建北向代理
				north = std::make_shared<North>();
				ret = pluginMgr_->CreateNorth(northName, north);
				if (ret != SUCCESS_X) {
					Error("CreateNorth northName:{} failed:{}", northName, getErrMsg(ret));
					return ret;
				}
				Info("CreateNorth northName:{} success", northName);

				//根据北向代理名称找到对应的代理配置
				conf = pluginMgr_->GetNorthConf(agentName);
				if (conf == nullptr) {
					Error("GetNorthConf cannot find NorthConf of {}", agentName);
					return NOT_EXIST_ERROR;
				}

				//初始化北向代理
				ret = initNorth(north, conf);
				if (ret != SUCCESS_X) {
					Error("initNorth northName:{} failed:{}", northName, getErrMsg(ret));
					return ret;
				}
				Info("initNorth northName:{} success", northName, it.second);

				//管理北向代理
				setNorthByName(northName, north);
			}

			return SUCCESS_X;
		}

		int NorthApp::initNorth(const std::shared_ptr<North> &north, const NorthConf * conf) {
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
			int ret = north->InitNorth(pl);
			if (ret != SUCCESS_X) {
				Error("InitNorth northName:{} failed:{}", conf->name, getErrMsg(ret));
			} else {
				Info("InitNorth northName:{} success", conf->name);
			}
			return ret;
		}

		std::shared_ptr<North> NorthApp::findNorthByName(const std::string &northName) {
			std::lock_guard<std::mutex> lock(nameToNorthLock_);
			auto it = nameToNorth_.find(northName);
			if (it != nameToNorth_.end()) {
				return it->second;
			}
			return nullptr;
		}

		void NorthApp::setNorthByName(const std::string &northName, const std::shared_ptr<North> &north) {
			nameToNorthLock_.lock();
			nameToNorth_[northName] = north;
			nameToNorthLock_.unlock();
		}

		IApp * CreateApp() {
			return NorthApp::GetInstance();
		}

	} //namespace xboard
} //namespace xbrother
