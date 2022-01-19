#include <algorithm>

#include "internal/app/collect/collect_app.h"
#include "internal/app/collect/datatransit.h"

#include "internal/appmgr/app_manager.h"
#include "internal/pkg/util/valuetrans.h"

#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/error/error_code.h"
#include "pkg/cmdbapi/resource_helper.h"

using grpc::ServerBuilder;
using board::TestOpItem;
using board::DriverDebug;

//抓包状态，0停止抓包，1启动抓包
enum CaptureStatus : unsigned char {
	CAPTURE_STATUS_STOP,
	CAPTURE_STATUS_START
};

namespace xbrother {
	namespace xboard {

		CollectApp * CollectApp::g_pCollectApp = new CollectApp;

		CollectApp::CollectApp() :
			isStarted(false),
			isV3_(false),
			collect_main_thread_status_(false),
			processApp_(nullptr) {
			}

		CollectApp::~CollectApp() {
		}

		CollectApp * CollectApp::GetInstance() {
			return g_pCollectApp;
		}

		int CollectApp::Init(IAppContext * context) {
			int ret = 0;
			if (context == nullptr) {
				Error("context is null");
				return PARAMS_ERROR;
			}

			//解析collect服务配置文件
			cfg_ = std::make_shared<CollectConf>();
			AppManager * appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast AppManager failed");
				return PARAMS_ERROR;
			}
			AppConf * appConf = appmgr->GetAppConfByName("collect");
			if (!appConf) {
				Error("GetAppConfByName collect return null");
				return PARAMS_ERROR;
			}
			xpack::json::decode_file(appConf->conf, *cfg_);

			//获取下游的处理器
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

			//KE产品版本
			if (!cfg_->common.product.empty()) {
				isV3_ = cfg_->common.version == "v3";
			}

			//初始化CMDB客户端
			if (SUCCESS_X != (ret = resource::ResourceHelper::getHelper().Init(
							cfg_->resource.mode, cfg_->resource.path,
							cfg_->resource.ip, cfg_->resource.port,
							cfg_->resource.retry_times, cfg_->resource.timeout,
							cfg_->resource.per_count, cfg_->resource.list_uri,
							cfg_->resource.info_uri, cfg_->resource.count_uri))) {
				Error("cmdb ResourceHelper init failed:{}", getErrMsg(ret));
				return ret;
			}
			Info("cmdb ResourceHelper init success");

			//设置测点配置表目录
			//if (!loadManage::setTemplateDir(cfg_->tmpl.path, 60)) {
			//	Fatal("template init failed");
			//	return false;
			//}
			//Info("template path:{}", cfg_->tmpl.path);

			//设置协议配置表目录
			//if (!protocol::protocol::setTemplateDir(cfg_->protocol.path)) {
			//	Fatal("protocol init failed");
			//	return false;
			//}
			//Info("protocol path:{}", cfg_->protocol.path);

			//加载编解码函数
			//parser::parserManage::getParserManage().initMappingEncodeFunc();
			//parser::parserManage::getParserManage().initMappingDecodeFunc();
			//Info("parser init");

			//初始化Agent插件管理器
			pluginMgr_ = std::make_shared<AgentPluginManager>();
			if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
							cfg_->agent_manager.agents,
							cfg_->agent_manager.protocol_path,
							cfg_->agent_manager.plugin_path))) {
				Error("agent plugin manager init failed:{}", getErrMsg(ret));
				return PLUGIN_INIT_ERROR;
			}
			Info("agent plugin manager init succes");

			//初始化失败队列
#ifdef LIBGO
			updateFailQueue_ = std::make_shared<co_chan<std::string>>(cfg_->agent_manager.failQueue.capacity);
#else
			updateFailQueue_ = std::make_shared<std::list<std::string>>();
#endif
			if (updateFailQueue_ == nullptr) {
				Error("updateFailQueue init failed");
				return QUEUE_INIT_ERROR;
			}
			Info("updateFailQueue init success");
			return SUCCESS_X;
		}

		int CollectApp::Start() {
			int ret = 0;
			if (!isStarted) {
				//从CMDB获取所有设备
				std::shared_ptr<resource::IBoardItems> bis;
				if (SUCCESS_X != (ret = resource::ResourceHelper::getHelper().getResource()->GetAllBoards(bis))) {
					Error("cmdb ResourceHelper GetAllBoards failed:{}", getErrMsg(ret));
					return ret;
				}

				//转成设备列表
				std::vector<std::shared_ptr<resource::IBoardItem>> boards;
				bis->GetBoardItems(boards);
				Info("cmdb ResourceHelper GetAllBoards return {} boards", boards.size());

				//启动采集代理，加载设备准备采集
				for (auto &board : boards) {
					ret = addBoard(board);
					if (ret == SUCCESS_X) {
						Info("addBoard board:{} success", board->GetResourceID());
					} else {
						Error("addBoard board:{} failed", board->GetResourceID());
						return ret;
					}
				}

				//失败队列重试函数
				auto updateFailRetryFunc = [&] {
					bool flag = false;
					std::string resID;
					int ret = 0;

					Info("retry thread for failqueue started success");
					while (collect_main_thread_status_) {
						//从失败队列拿设备ID
#ifdef LIBGO
						flag = updateFailQueue_->TryPop(resID);
#else
						updateFailQueueLock_.lock();
						if (!updateFailQueue_->empty()) {
							resID = updateFailQueue_->front();
							updateFailQueue_->pop_front();
							flag = true;
						} else {
							flag = false;
						}
						updateFailQueueLock_.unlock();
#endif

						//拿到设备ID则相应的采集代理更新设备，否则sleep
						if (flag && !resID.empty() && resID[0] != 'd') {
							ret = updateBoard(resID);
							if (ret == RESOURCE_GET_ERROR) { //获取CMDB信息失败，继续重试
#ifdef LIBGO
								flag = updateFailQueue_->TryPush(resID);
#else
								updateFailQueueLock_.lock();
								if (updateFailQueue_->size() < static_cast<size_t>(cfg_->agent_manager.failQueue.capacity)) {
									updateFailQueue_->emplace_back(resID);
									flag = true;
								} else {
									flag = false;
								}
								updateFailQueueLock_.unlock();
#endif
								if (!flag) { //队列满，需检查CMDB服务
									Fatal("updateBoard TryPush resID:{} failed:queue is full", resID);
								}
							} else if (ret != SUCCESS_X) { //其他错误，放弃重试
								Error("updateBoard resID:{} failed:give up retrying", resID);
							}
						} else {//休眠若干毫秒
#ifdef LIBGO
							co_sleep(cfg_->agent_manager.failQueue.sleepInterval);
#else
							std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->agent_manager.failQueue.sleepInterval));
#endif
						}
					}
					Info("retry thread for failqueue stopped success");
				};

				collect_main_thread_status_ = true;
#ifdef LIBGO
				//启动失败队列重试协程
				go updateFailRetryFunc;

				//以独立的线程运行，并启动协程调度
				std::thread tm([&]{ co_sched.Start(cfg_->agent_manager.coroutine.minThreadNumber, cfg_->agent_manager.coroutine.maxThreadNumber); });
#else
				//启动失败队列重试线程
				std::thread tm(updateFailRetryFunc);
#endif
				Info("collect app started success");
				collect_main_thread_.swap(tm);
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int CollectApp::Stop() {
			int ret1 = 0;
			if (isStarted) {
				{//释放掉采集代理
					int ret2 = 0;
#ifdef LIBGO
					std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
					std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
					for (auto &agent: nameToAgent_) {
						ret2 = agent.second->FreeDrv();
						if (ret2 != SUCCESS_X) {
							ret1 = ret2;
							Error("FreeDrv agentName:{} failed:{}", agent.first, getErrMsg(ret2));
						} else {
							Info("FreeDrv agentName:{} success", agent.first);
						}
					}
				}

#ifdef LIBGO
				//停止协程调度
				co_sched.Stop();
#endif
				//释放采集线程
				collect_main_thread_status_ = false;
				collect_main_thread_.join();
				Info("collect app stopped success");
				isStarted = false;
			}

			return ret1;
		}

		std::string CollectApp::GetName() {
			return "collect";
		}

		std::string CollectApp::GetVersion() {
			return "0.0.1";
		}

		int CollectApp::GetTest(const ResourceID* request, TestResp* response) {
			//定位到Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<int> res;
			int ret = agent->TestConnection(resID, res);
			if (ret != SUCCESS_X) {
				Error("{} agent TestConnection resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//国际化没考虑，你懂的，一个月就要搞定采集重构！
			auto testErrMsg = [] (int err_code) -> std::string {
				if (err_code == 0)
					return "正常";
				return "操作失败";
			};

			//此设计不合理，与Agent定义潜规则，即第一个返回打开端口测试结果，第二个返回收发命令测试结果
			//应该不依赖于前后约定的潜规则，返回operate、errcode、errmsg三元组，你懂的，一个月就要搞定采集重构！
			int size = res.size();
			if (size > 0) {
				TestOpItem * item = response->add_operates();
				item->set_operate("打开端口");
				item->set_err_code(res[0]);
				item->set_err_msg(testErrMsg(res[0]));
			}
			if (size > 1) {
				TestOpItem * item = response->add_operates();
				item->set_operate("收发命令");
				item->set_err_code(res[0]);
				item->set_err_msg(testErrMsg(res[0]));
			}
			return ret;
		}

		int CollectApp::GetValue(const ResourceID* request, GetValueResp* response) {
			//定位到Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::string> ids{resID};
			std::vector<SpotValue> values;
			int ret = agent->GetValue(ids, values);
			if (ret != SUCCESS_X) {
				Error("{} agent GetValue resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//返回结果
			for (auto & spot : values) {
				board::SpotValue * sv = response->add_spots();
				ret = SpotValue_Agent2Proto(spot, sv);
				if (ret != SUCCESS_X) {
					Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
					return ret;
				}
			}

			return ret;
		}

		int CollectApp::GetValueKE(const ResourceID* request, GetValueKEResp* response) {
			//定位到Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::string> ids{resID};
			std::vector<SpotValue> values;
			int ret = agent->GetValue(ids, values);
			if (ret != SUCCESS_X) {
				Error("{} agent GetValue resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//返回结果
			for (auto & spot : values) {
				board::SpotValueKE * sv = response->add_spots();
				ret = SpotValue_Agent2Proto(spot, sv);
				if (ret != SUCCESS_X) {
					Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
					return ret;
				}

				if (isV3_) {
					sv->set_resource_id(resID + "_" + spot.resource_id);
				} else {
					sv->set_resource_id(spot.resource_id);
				}
			}

			return ret;
		}

		int CollectApp::GetDebug(const ResourceDebugID* request, GetDebugResp* response) {
			//定位到Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::string logs;
			const std::string & debugID = request->debug_id();
			int ret = agent->DebugConnection(resID, debugID, logs);
			if (ret != SUCCESS_X) {
				Error("{} agent DebugConnection resID:{} debugID:{} failed:{}",
						findNameByAgent(agent), resID, debugID, getErrMsg(ret));
				return ret;
			}

			//返回结果
			response->set_resource_id(resID);
			response->set_debug_id(debugID);
			response->set_version("2.0");
			response->set_commands(logs);
			return 0;
		}

		int CollectApp::GetSpot(const ResourceID* request, GetSpotResp* response) {
			//伍志锡：此接口（R4代码）没找到用处，故不实现
			return 0;
		}

		int CollectApp::GetStatus(const ResourceIDs* request, GetStatusResp* response) {
			//构造测点数组
			int size = request->resource_id_size();
			std::vector<std::string> ids(size);
			for (int i = 0; i < size; ++i) {
				ids[i] = request->resource_id(i);
			}

			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(ids, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			for (auto & a : agentToResIDs) {
				std::vector<SpotValue> values;
				ret = a.first->GetValue(a.second, values);
				if (ret != SUCCESS_X) {
					Error("{} agent GetValue failed:{}",
							findNameByAgent(a.first), getErrMsg(ret));
					return ret;
				}

				//返回结果（返回结构奇葩，status和is_collect重叠，name和error_code不知道干啥用）
				for (auto & board : values) {
					board::BoardInfo * info = response->add_boards();
					info->set_resource_id(board.resource_id);
					//info->set_name(); //接口未返回，故跳过
					info->set_is_collect(board.status != StopCollect);
					info->set_status(board.status);
					//info->set_error_code(); //接口未返回，故跳过
				}
			}

			return ret;
		}

		int CollectApp::DelDevice(const ResourceIDs* request, Empty* response) {
			//构造测点数组
			int size = request->resource_id_size();
			std::vector<std::string> ids(size);
			for (int i = 0; i < size; ++i) {
				ids[i] = request->resource_id(i);
			}

			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(ids, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			for (auto & pair : agentToResIDs) {
				//Agent接口设计没考虑批量接口，故只能循环，你懂的！
				for (auto & resID : pair.second) {
					ret = pair.first->DeleteBoard(resID);
					if (ret != SUCCESS_X) {
						Error("{} agent DeleteBoard resID:{} failed:{}",
								findNameByAgent(pair.first), resID, getErrMsg(ret));
						return ret;
					}
				}
			}

			return ret;
		}

		int CollectApp::GetTask(const ResourceID* request, CommonMsg* response) {
			//定位Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口，capture/status表示获取抓包状态
			std::string params;
			std::string res;
			int ret = agent->AdvanceRPC(resID, "capture/status", params, res);
			if (ret != SUCCESS_X) {
				Error("{} agent AdvanceRPC resID:{} capture/status failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}
			if (res.empty()) {
				Error("{} agent AdvanceRPC resID:{} capture/status return null",
						findNameByAgent(agent), resID);
				return UNKNOW_ERROR;
			}

			//返回结果
			response->set_data(res);
			return ret;
		}

		int CollectApp::GetTaskCommand(const ResourceID* request, GetTaskCommandResp* response) {
			//伍志锡：接口未定义，暂不实现
			return 0;
		}

		int CollectApp::PostValue(const PostValueReq* request, PostValueResp* response) {
			//需要的测点
			std::unordered_map<std::string, bool> needSpots;
			int size = request->spots_size();
			for (int i = 0; i < size; ++i) {
				needSpots[request->spots(i)] = true;
			}

			//定位到Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::string> ids{resID};
			std::vector<SpotValue> values;
			int ret = agent->GetValue(ids, values);
			if (ret != SUCCESS_X) {
				Error("{} agent GetValue resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//返回结果
			response->set_resource_id(resID);
			for (auto & spot : values) {
				//只提取需要的测点值
				if (needSpots.find(spot.resource_id) != needSpots.end()) {
					board::SpotValue * sv = response->add_spots();
					ret = SpotValue_Agent2Proto(spot, sv);
					if (ret != SUCCESS_X) {
						Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
						return ret;
					}
				}
			}

			return ret;
		}

		int CollectApp::PostValueKE(const PostValueReq* request, PostValueKEResp* response) {
			//需要的测点
			std::unordered_map<std::string, bool> needSpots;
			int size = request->spots_size();
			for (int i = 0; i < size; ++i) {
				needSpots[request->spots(i)] = true;
			}

			//定位到Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::string> ids{resID};
			std::vector<SpotValue> values;
			int ret = agent->GetValue(ids, values);
			if (ret != SUCCESS_X) {
				Error("{} agent GetValue resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//返回结果
			response->set_resource_id(resID);
			for (auto & spot : values) {
				//只提取需要的测点值
				if (needSpots.find(spot.resource_id) != needSpots.end()) {
					board::SpotValueKE * sv = response->add_spots();
					ret = SpotValue_Agent2Proto(spot, sv);
					if (ret != SUCCESS_X) {
						Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
						return ret;
					}
				}
			}

			return ret;
		}

		int CollectApp::PostStatus(const PostStatusReq* request, Empty* response) {
			//构造测点数组
			int size = request->resource_id_size();
			std::vector<std::string> ids(size);
			for (int i = 0; i < size; ++i) {
				ids[i] = request->resource_id(i);
			}

			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(ids, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			const bool & is_collect = request->is_collect();
			for (auto & pair : agentToResIDs) {
				//有批量接口，点赞！
				if (is_collect) { //只修改采集状态
					ret = pair.first->StartBoardCollect(pair.second);
				} else { //只修改采集状态
					ret = pair.first->StopBoardCollect(pair.second);
				}

				if (ret != SUCCESS_X) {
					Error("{} agent Start/Stop BoardCollect failed:{}",
							findNameByAgent(pair.first), getErrMsg(ret));
					return ret;
				}
			}

			return ret;
		}

		int CollectApp::PostControl(const PostControlReq* request, Empty* response) {
			//由传入测点ID得到设备ID
			std::string boardID;
			std::vector<std::string> v;
			const std::string & spotID = request->resource_id();
			util::SplitString(spotID, "_", v);
			if (v.size() > 1) {
				boardID = v[0] + "_" + v[1];
			} else {
				Error("resID:{} format err", spotID);
				return PARAMS_ERROR;
			}

			//定位Agent
			auto agent = findAgentByResourceID(boardID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口，已被variant折腾疯了！
			int ret = 0;
			if (request->has_int64value()) {
				ret = agent->Control(boardID, spotID, request->int64value());
			} else if (request->has_doublevalue()) {
				ret = agent->Control(boardID, spotID, request->doublevalue());
			} else if (request->has_stringvalue()) {
				ret = agent->Control(boardID, spotID, request->stringvalue());
			} else {
				Error("resID:{} has no value", spotID);
				return PARAMS_ERROR;
			}

			if (ret != SUCCESS_X) {
				Error("{} agent Control resID:{} failed:{}",
						findNameByAgent(agent), spotID, getErrMsg(ret));
			}
			return ret;
		}

		int CollectApp::PostDevice(const ResourceIDs* request, Empty* response) {
			//构造测点数组
			int size = request->resource_id_size();
			std::vector<std::string> ids(size);
			for (int i = 0; i < size; ++i) {
				ids[i] = request->resource_id(i);
			}

			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(ids, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			bool flag = false;
			for (auto & pair : agentToResIDs) {
				//Agent接口设计没考虑批量接口，故只能循环，你懂的！
				for (auto & resID : pair.second) {
					//此处可优化为调用CMDB批量接口，时间紧任务重，老板每天除了看日报还要看git提交代码，你敢想？
					ret = updateBoard(resID, pair.first);
					if (ret == RESOURCE_GET_ERROR) { //获取CMDB信息失败，重试
#ifdef LIBGO
						flag = updateFailQueue_->TryPush(resID);
#else
						updateFailQueueLock_.lock();
						if (updateFailQueue_->size() < static_cast<size_t>(cfg_->agent_manager.failQueue.capacity)) {
							updateFailQueue_->emplace_back(resID);
							flag = true;
						} else {
							flag = false;
						}
						updateFailQueueLock_.unlock();
#endif
						if (!flag) { //队列满，需检查CMDB服务
							Fatal("updateBoard TryPush resID:{} failed:queue is full", resID);
							return ret;
						} else {
							ret = SUCCESS_X;
						}
					} else if (ret != SUCCESS_X) { //其他错误，放弃重试
						Fatal("updateBoard resID:{} failed:give up retrying", resID);
						ret = SUCCESS_X;
					}
				}
			}

			return ret;
		}

		int CollectApp::PostTask(const TaskInfo* request, Empty* response) {
			//定位Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//构造参数
			std::string params, res;
			const int & status = request->status();
			if (request->ip().empty()) {
				params += "status=" + std::to_string(status) + ";";
				params += "commands=" + request->commands() + ";";
				params += "file_size=" + std::to_string(request->file_size()) + ";";
				params += "file_path=" + request->file_path() + ";";
			} else {
				params += "ip=" + request->ip() + ";";
				params += "port=" + std::to_string(request->port()) + ";";
				params += "duration=" + std::to_string(request->duration()) + ";";
				params += "status=" + std::to_string(status) + ";";
				params += "commands=" + request->commands() + ";";
			}

			//调用Agent接口
			int ret = 0;
			if (status == CAPTURE_STATUS_START) {
				ret = agent->AdvanceRPC(resID, "capture/start", params, res);
			} else if (status == CAPTURE_STATUS_STOP) {
				ret = agent->AdvanceRPC(resID, "capture/stop", params, res);
			} else {
				Error("status:{} failed:wrong params", status);
				return PARAMS_ERROR;
			}

			if (ret != SUCCESS_X) {
				Error("{} agent AdvanceRPC resID:{} status:{} params:{} failed:{}",
						findNameByAgent(agent), resID, status, params, getErrMsg(ret));
			}
			return ret;
		}

		int CollectApp::PostDriverSetting(const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			//伍志锡：接口未定义，暂不实现
			return 0;
		}

		int CollectApp::PostDriverDebug(const PostDriverDebugReq* request, Empty* response) {
			//定位Agent
			const std::string & resID = request->debug_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			int ret = 0;
			bool is_collect = false;
			if (request->status() == 1) {//魔鬼数字，先照搬，一个月就要搞定采集重构，你懂的！
				std::string res;
				ret = agent->AdvanceRPC(resID, "setdebug", request->commands(), res);
				if (ret != SUCCESS_X) {
					Error("{} agent AdvanceRPC resID:{} setdebug params:{} failed:{}",
							findNameByAgent(agent), resID, request->commands(), getErrMsg(ret));
					return ret;
				}
				is_collect = true;
			}

			//改变采集状态
			std::vector<std::string> ids{resID};
			if (is_collect) {
				ret = agent->StartBoardCollect(ids);
			} else {
				ret = agent->StopBoardCollect(ids);
			}
			if (ret != SUCCESS_X) {
				Error("{} agent Start/Stop BoardCollect resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
			}
			return ret;
		}

		int CollectApp::GetDriverDebug(const ResourceDebugID* request, GetDriverDebugResp* response) {
			//伍志锡：接口未定义，暂不实现
			return 0;

			/*
			//定位Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
			return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::shared_ptr<CommandLogInfo>> logs;
			int ret = agent->Debug(resID, request->debug_id(), logs);
			if (ret != SUCCESS_X) {
			Error("{} agent Debug resID:{} failed:{}",
			findNameByAgent(agent), resID, getErrMsg(ret));
			return ret;
			}
			std::vector<std::string> resource_list{resID};
			std::vector<std::shared_ptr<BoardStatus>> statuss;
			ret = agent->GetStatus(resource_list, statuss);
			if (ret != SUCCESS_X) {
			Error("{} agent GetStatus resID:{} failed:{}",
			findNameByAgent(agent), resID, getErrMsg(ret));
			return ret;
			}

			//调试结果
			for (auto &cmd : logs) {
			DriverDebug * dd = response->add_debug_info();
			for (auto &c : cmd->content) {
			dd->add_content(c);
			}
			dd->set_is_tip(cmd->command_id < 0);
			dd->set_has_error(cmd->error_code != SUCCESS_X);
			dd->set_error_msg(getErrMsg(cmd->error_code));
			}

			//根据采集状态判断是否调试结束
			bool end = true;
			if (!statuss.empty()) {
			end = !statuss[0]->is_collect;
			}

			response->set_debug_id(resID);
			response->set_end(end);
			return ret;
			*/
		}

		int CollectApp::PostDevicePrivate(const PostDevicePrivateReq* request, CommonMsg* response) {
			//定位Agent
			const std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::string res;
			int ret = agent->AdvanceRPC(resID, request->operate(), request->data(), res);
			if (ret != SUCCESS_X) {
				Error("{} agent AdvanceRPC resID:{} operate:{} params:{} failed:{}",
						findNameByAgent(agent), resID, request->operate(), request->data(), getErrMsg(ret));
				return ret;
			}

			//返回结果
			response->set_data(res);
			return ret;
		}

		int CollectApp::GetConfigUI(const Empty* request, CommonMsg* response) {
			//伍志锡：需要前后端协同调整，第一阶段暂不实现
			return 0;

			/*
			   int ret = 0;
			   std::string configUI;
			   std::string res;

			//遍历Agent，调用接口获取ConfigUI
			for (auto & na : nameToAgent_) {
			ret = na.second->GetConfigUI(configUI);
			if (ret != SUCCESS_X) {
			Error("{} agent GetConfigUI failed:{}",
			na.first, getErrMsg(ret));
			return ret;
			}

			//构建ConfigUI结构，前后端协商后调整
			res += configUI;
			}

			//返回结果
			response->set_data(res);
			return ret;
			*/
		}

		int CollectApp::PushValue(const PushValueReq* request, Empty* response) {
			//将请求序列化成字符串，由下游处理器的订阅者理解data格式
			std::string data;
			if (!request->SerializeToString(&data)) {
				Error("SerializeToString failed");
				return PROTOBUF_SERIAL_ERROR;
			}

			//将数据发送给下游的处理器，传入队列名和数据
			int ret = processApp_->Publish(cfg_->processQueue.pushValueQueue, data);
			if (ret != SUCCESS_X) {
				Error("Publish to processor queue:{} failed:{}",
						cfg_->processQueue.pushValueQueue, getErrMsg(ret));
			}

			return ret;
		}

		bool CollectApp::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
			//构造请求参数
			PushValueReq request;
			int ret = SpotValue_Agent2Proto(bv, request.mutable_board());
			if (ret != SUCCESS_X) {
				Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
				return false;
			}
			for (auto & value : svs) {
				int ret = SpotValue_Agent2Proto(value, request.add_spots());
				if (ret != SUCCESS_X) {
					Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
					return false;
				}
			}

			//调用接口
			Empty response;
			ret = PushValue(&request, &response);
			if (ret != SUCCESS_X) return false;
			return true;
		}

		int CollectApp::PullValue(const ResourceIDs* request, PullValueResp* response) {
			//构造参数
			int size = request->resource_id_size();
			std::vector<std::string> ids(size);
			for (int i = 0; i < size; ++i) {
				ids[i] = request->resource_id(i);
			}

			//调用接口
			std::vector<SpotValue> svs;
			if (!PullValue(ids, svs)) {
				return UNKNOW_ERROR;
			}

			//构造返回结果
			int ret = 0;
			for (auto & value : svs) {
				ret = SpotValue_Agent2Proto(value, response->add_spots());
				if (ret != SUCCESS_X) {
					Error("SpotValue_Agent2Proto failed:{}", getErrMsg(ret));
					return ret;
				}
			}

			return SUCCESS_X;
		}

		bool CollectApp::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(ids, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return false;
			}

			//调用Agent接口
			svs.reserve(ids.size());
			for (auto & pair : agentToResIDs) {
				//svs预申请内存空间，供各个Agent共享
				//Agent实现GetValue时只可往svs中push_back数据
				ret = pair.first->GetValue(pair.second, svs);
				if (ret != SUCCESS_X) {
					Error("{} agent GetValue failed:{}",
							findNameByAgent(pair.first), getErrMsg(ret));
					return false;
				}
			}

			return true;
		}

		int CollectApp::addBoard(const std::shared_ptr<resource::IBoardItem> &board) {
			//构建设备信息BoardInfo
			BoardInfo boardInfo;
			std::string board_agent_name;
			AgentConf * conf;
			int ret = constructBoardInfo(board, boardInfo, board_agent_name, conf);
			if (ret != SUCCESS_X) {
				Error("constructBoardInfo failed");
				return ret;
			}

			//如果采集代理未创建，则创建采集代理并初始化，否则返回创建过的采集代理
			bool newFlag = false;
			std::shared_ptr<Agent> agent = createAgent(board_agent_name, newFlag);
			if (agent == nullptr) {
				Error("createAgent agentName:{} return null", board_agent_name);
				return AGENT_CREATE_ERROR;
			}
			if (newFlag) {//新创建采集代理初始化
				ret = initAgent(conf->path, board_agent_name, agent);
				if (ret != SUCCESS_X) {
					Error("initAgent path:{} agentName:{} failed:{}", 
							conf->path, board_agent_name, getErrMsg(ret));
					return ret;
				}
				Info("initAgent path:{} agentName:{} success",
						conf->path, board_agent_name);
			}

			//管理采集代理
			nameToAgentLock_.lock();
			nameToAgent_[board_agent_name] = agent;
			agentToName_[agent] = board_agent_name;
			nameToAgentLock_.unlock();

			//采集代理添加设备并自动启动采集
			ret = agent->AddBoard(boardInfo);
			if (ret != SUCCESS_X) {
				Error("AddBoard agentName:{} board:{} failed:{}", 
						board_agent_name, boardInfo.resource_id, getErrMsg(ret));
				return ret;
			}
			Info("AddBoard agentName:{} board:{} success",
					board_agent_name, boardInfo.resource_id);

			//构建测点与采集代理映射关系
#ifdef LIBGO
			std::lock_guard<co_mutex> lock(resToAgentLock_);
#else
			std::lock_guard<std::mutex> lock(resToAgentLock_);
#endif
			auto it = resToAgent_.find(boardInfo.resource_id);
			if (it == resToAgent_.end()) {
				resToAgent_[boardInfo.resource_id] = agent;
			} else if (it->second != agent) {//不允许同一设备加载到多个采集代理
				Error("AddBoard board:{} to agentName:{} but added to agentName:{} before",
						boardInfo.resource_id, board_agent_name, findNameByAgent(it->second));
				return AGENT_CROSS_COLLECT_ERROR;
			}

			return SUCCESS_X;
		}

		int CollectApp::updateBoard(const std::string &resID, std::shared_ptr<Agent> agent) {
			//获取CMDB信息
			std::shared_ptr<resource::IBoardItem> bi;
			bi = resource::ResourceHelper::getHelper().getResource()->QueryBoardByResourceID(resID);
			if (bi == nullptr) {
				Error("QueryBoardByResourceID board:{} failed:{}", resID, getErrMsg(RESOURCE_GET_ERROR));
				return RESOURCE_GET_ERROR;
			}

			//如果参数传入Agent则直接用之，否则根据设备ID找相应的Agent
			int ret = 0;
			if (agent == nullptr) {
				agent = findAgentByResourceID(resID);
				if (agent == nullptr) {
					Info("findAgentByResourceID board:{} return null, try to addBoard", resID);

					//如果找不到Agent，说明此设备为新加载设备，调用addBoard接口
					ret = addBoard(bi);
					if (ret != SUCCESS_X) {
						Error("addBoard board:{} failed:{}", resID, getErrMsg(ret));
						return ret;
					}
				}
			}

			//构建BoardInfo
			BoardInfo boardInfo;
			std::string board_agent_name;
			AgentConf * conf;
			ret = constructBoardInfo(bi, boardInfo, board_agent_name, conf);
			if (ret != SUCCESS_X) {
				Error("constructBoardInfo failed");
				return ret;
			}

			//调用Agent的更新设备接口
			ret = agent->UpdateBoard(boardInfo);
			if (ret != SUCCESS_X) {
				Error("{} agent UpdateBoard board:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
			} else {
				Info("{} agent UpdateBoard board:{} success",
						findNameByAgent(agent), resID);
			}
			return ret;
		}

		int CollectApp::constructBoardInfo(const std::shared_ptr<resource::IBoardItem> &boardIn, BoardInfo &boardOut, std::string &agentName, AgentConf * &conf) {
			//从CMDB获取的设备配置信息转成Agent内部结构
			int ret = resource::BoardItemToBoardInfo(boardIn, boardOut);
			if (ret != SUCCESS_X) {
				Error("BoardItemToBoardInfo board:{} failed:{}", boardIn->GetResourceID(), getErrMsg(ret));
				return ret;
			}

			//根据协议类型确定采集代理名称
			ret = pluginMgr_->GetAgentName(boardOut.protocol, agentName);
			if (ret != SUCCESS_X) {
				Error("GetAgentName protocol:{} failed:{}", boardOut.protocol, getErrMsg(ret));
				return ret;
			}

			//根据采集代理名称找到对应的采集代理配置
			conf = pluginMgr_->GetAgentConf(agentName);
			if (conf == nullptr) {
				Error("GetAgentConf cannot find AgentConf of {}", agentName);
				return NOT_EXIST_ERROR;
			}

			//补全字段，driver字段无法从CMDB获取，尴尬！
			boardOut.driver = conf->plugin;
			return SUCCESS_X;
		}

		std::shared_ptr<Agent> CollectApp::createAgent(const std::string &agentName, bool &newFlag) {
			{//已经创建过Agent，直接返回
#ifdef LIBGO
				std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
				std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
				auto it = nameToAgent_.find(agentName);
				if (it != nameToAgent_.end()) {
					return it->second;
				}
			}

			//未创建过则创建采集代理
			std::shared_ptr<Agent> agent = std::make_shared<Agent>();
			int ret = pluginMgr_->CreateAgent(agentName, agent);
			if (ret != SUCCESS_X) {
				Error("CreateAgent agentName:{} failed:{}", agentName, getErrMsg(ret));
				return nullptr;
			} else {
				Info("CreateAgent agentName:{} success", agentName);
				newFlag = true;
				return agent;
			}
		}

		int CollectApp::initAgent(const std::string &path, const std::string &agentName, const std::shared_ptr<Agent> &agent) {
			//创建数据中转站并初始化
			IPlatform * pl;
			if (path == "local") {
				DataTransitLocal * dt = DataTransitLocal::Instance();
				dt->Init(this, &(cfg_->datatransit));
				pl = dt;
			} else if (path == "remote") {
				DataTransitRemote * dt = DataTransitRemote::Instance();
				dt->Init(this, &(cfg_->datatransit));
				pl = dt;
			} else {
				Error("create path:{} datatransit failed:path is not local or remote", path);
				return PARAMS_ERROR;
			}

			//初始化采集代理
			int ret = agent->InitDrv(pl);
			if (ret != SUCCESS_X) {
				Error("InitDrv agentName:{} failed:{}", agentName, getErrMsg(ret));
			} else {
				Info("InitDrv agentName:{} success", agentName);
			}
			return ret;
		}

		std::shared_ptr<Agent> CollectApp::findAgentByResourceID(const std::string &resourceID) {
			if (resourceID.empty()) {
				return nullptr;
			}

#ifdef LIBGO
			std::lock_guard<co_mutex> lock(resToAgentLock_);
#else
			std::lock_guard<std::mutex> lock(resToAgentLock_);
#endif
			auto it = resToAgent_.find(resourceID);
			if (it == resToAgent_.end()) {
				return nullptr;
			}
			return it->second;
		}

		std::string CollectApp::findNameByAgent(const std::shared_ptr<Agent> &agent) {
			if (agent == nullptr) {
				return "";
			}

#ifdef LIBGO
			std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
			std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
			auto it = agentToName_.find(agent);
			if (it == agentToName_.end()) {
				return "";
			}
			return it->second;
		}

		int CollectApp::groupResourceIDsByAgent(const std::vector<std::string> &ids, std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> &agentToResIDs) {
			for (auto & id : ids) {
				auto agent = findAgentByResourceID(id);
				if (agent == nullptr) {
					return NOT_EXIST_ERROR;
				}

				auto it = agentToResIDs.find(agent);
				if (it == agentToResIDs.end()) {
					agentToResIDs[agent] = std::vector<std::string>();
				} else {
					it->second.push_back(id);
				}
			}
			return SUCCESS_X;
		}

		IApp * CreateApp() {
			return CollectApp::GetInstance();
		}

	} //namespace xboard
} //namespace xbrother
