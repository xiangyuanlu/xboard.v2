#include <algorithm>

#include "collect_app.h"

#include "internal/appmgr/app_manager.h"
#include "internal/pkg/error/error_code.h"

#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/cmdbapi/resource_helper.h"

#include "third_party/libgo/libgo/coroutine.h"

using grpc::ServerBuilder;
using board::TestOpItem;
using board::DriverDebug;

namespace xbrother {
	namespace xboard {

		CollectApp::CollectApp() : {
			isStarted = false;
			isV3_ = false;
			cfg_ = nullptr;
			pluginMgr_ = new AgentPluginManager;
		}

		CollectApp::~CollectApp() {
			delete pluginMgr_;
		}

		bool CollectApp::Init(IAppContext * context) {
			if (context == nullptr) {
				Error("context is null");
				return false;
			}

			//解析collect服务配置文件
			cfg_ = std::make_shared<CollectConf>();
			AppManager * appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast failed");
				return false;
			}
			xpack::json::decode_file(appmgr->GetXboardConf()->collect.conf, *cfg_);

			//获取下游的处理器
			processor_ = appmgr->GetProcessAPP();
			if (processor_ == nullptr) {
				Error("GetProcessAPP failed");
				return false;
			}

			//KE产品版本
			if (!cfg_->common.product.empty()) {
				isV3_ = cfg_->common.version == "v3";
			}

			//初始化CMDB客户端
			if (!resource::ResourceHelper::getHelper().Init(cfg_->resource.mode,
						cfg_->resource.path, cfg_->resource.ip, cfg_->resource.port,
						cfg_->resource.retry_times, cfg_->resource.timeout,
						cfg_->resource.per_count, cfg_->resource.list_uri,
						cfg_->resource.info_uri, cfg_->resource.count_uri)) {
				Fatalf("resource init failed");
				return false;
			}
			Infof("resource init");

			//设置测点配置表目录
			//if (!loadManage::setTemplateDir(cfg_->tmpl.path, 60)) {
			//	Fatalf("template init failed");
			//	return false;
			//}
			//Info("template path:{}", cfg_->tmpl.path);

			//设置协议配置表目录
			//if (!protocol::protocol::setTemplateDir(cfg_->protocol.path)) {
			//	Fatalf("protocol init failed");
			//	return false;
			//}
			//Info("protocol path:{}", cfg_->protocol.path);

			//加载编解码函数
			//parser::parserManage::getParserManage().initMappingEncodeFunc();
			//parser::parserManage::getParserManage().initMappingDecodeFunc();
			//Infof("parser init");

			//初始化Agent插件管理器
			if (!pluginMgr_->Init(cfg_->agent_manager.agents,
						cfg_->agent_manager.protocol_path,
						cfg_->agent_manager.plugin_path)) {
				Errorf("plugin manager init failed");
				return false;
			}
			Infof("plugin init");

			//初始化失败队列
			updateFailQueue_ = std::make_shared<co_chan<std::string>>(cfg_->agent_manager.failQueueSize);
			if (updateFailQueue_ == nullptr) {
				Error("updateFailQueue init failed");
				return false;
			}
			Infof("updateFailQueue init");

			return true;
		}

		bool CollectApp::Start() {
			if (!isStarted) {
				//从CMDB获取所有设备
				std::shared_ptr<resource::IBoardItems> bis;
				if (!resource::ResourceHelper::getHelper().getResource()->GetAllBoards(bis)) {
					Errorf("resource GetAllBoards failed");
					return false;
				}

				//启动采集代理，加载设备准备采集
				std::vector<std::shared_ptr<resource::IBoardItem>> boards;
				bis->GetBoardItems(boards);
				for (auto &board : boards) {
					if (addBoard(board)) {
						Info("init addBoard {}", board->GetResourceID());
					} else {
						Error("init addBoard {} failed", board->GetResourceID());
						return false;
					}
				}

				//启动失败队列重试协程
				go [&] {
					bool flag = false;
					std::string resID;
					int ret = 0;

					while (true) {
						//等一天，真能等！
						flag = updateFailQueue_->TimedPop(resID, std::chrono::hours(24));
						if (flag && !resID.empty() && resID[0] != 'd') {
							ret = updateBoard(resID);
							if (ret == RESOURCE_GET_ERROR) { //获取CMDB信息失败，继续重试
								if (!updateFailQueue_->TryPush(resID)) { //队列满，需检查CMDB服务
									Fatal("updateBoard TryPush resID:{} failed:queue is full", resID);
								}
							} else if (ret != SUCCESS_X) { //其他错误，放弃重试
								Error("updateBoard resID:{} failed:give up retrying", resID);
							}
						}
					}
				};

				//以独立的线程运行，并启动协程调度
				std::thread tm([&]{ co_sched.Start(cfg_->agent_manager.coroutine.minThreadNumber, cfg_->agent_manager.coroutine.maxThreadNumber); });
				collect_main_thread_.swap(tm);
				isStarted = true;
			}

			return true;
		}

		bool CollectApp::Stop() {
			bool flag = true;
			if (isStarted) {
				{//释放掉采集代理
					int ret = 0;
					std::lock_guard<co_mutex> lock(nameToAgentLock_);
					for (auto &agent: nameToAgent_) {
						ret = agent.second->FreeDrv();
						if (ret != SUCCESS_X) {
							flag = false;
							Error("FreeDrv agentName:{} failed", agent.first, getErrMsg(ret));
						} else {
							Info("FreeDrv agentName:{}", agent.first);
						}
					}
				}

				//停止协程调度，释放采集线程
				co_sched.Stop();
				collect_main_thread_.join();
				Infof("CollectApp stopped");
				isStarted = false;
			}

			return flag;
		}

		std::string CollectApp::GetName() {
			return "collect";
		}

		std::string CollectApp::GetVersion() {
			return "0.0.1";
		}

		int CollectApp::GetTest(const ResourceID* request, TestResp* response) {
			//定位到Agent
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<int> res;
			int ret = agent->TestConnection(resID, res);
			if (ret != SUCCESS_X) {
				Error("{} agent Test {} failed:{}",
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
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::shared_ptr<SpotValue>> read_spots;
			std::vector<std::shared_ptr<SpotValue>> write_spots;
			int ret = agent->GetSpots(resID, read_spots, write_spots);
			if (ret != SUCCESS_X) {
				Error("{} agent GetSpots {} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//读测点数据（排除写测点）
			for (auto & spot : read_spots) {
				board::SpotValue * sv = response->add_spots();
				sv->set_resource_id(spot->resource_id);
				sv->set_value(spot->ValueToString());
				sv->set_time(spot->timestamp);
				sv->set_status(spot->status);

				auto it = find_if(write_spots.begin(), write_spots.end(),
						[&spot](std::shared_ptr<SpotValue> p){ return p->resource_id == spot->resource_id; });
				if (it != write_spots.end()) {
					write_spots.erase(it);
				}
			}

			//写测点数据
			for (auto & spot : write_spots) {
				board::SpotValue * sv = response->add_spots();
				sv->set_resource_id(spot->resource_id);
				sv->set_value(spot->ValueToString());
				sv->set_time(spot->timestamp);
			}

			return ret;
		}

		int CollectApp::GetValueKE(const ResourceID* request, GetValueKEResp* response) {
			//定位到Agent
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::shared_ptr<SpotValue>> read_spots;
			std::vector<std::shared_ptr<SpotValue>> write_spots;
			int ret = agent->GetSpots(resID, read_spots, write_spots);
			if (ret != SUCCESS_X) {
				Error("{} agent GetSpots {} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}

			//读测点数据（排除写测点）
			for (auto & spot : read_spots) {
				board::SpotValueKE * sv = response->add_spots();
				if (isV3_) {
					sv->set_resource_id(resID + "_" + spot->resource_id);
				} else {
					sv->set_resource_id(spot->resource_id);
				}
				sv->set_real_value(spot->ValueToString());
				sv->set_timestamp(spot->timestamp);
				sv->set_status(spot->status);

				auto it = find_if(write_spots.begin(), write_spots.end(),
						[&spot](std::shared_ptr<SpotValue> p){ return p->resource_id == spot->resource_id; });
				if (it != write_spots.end()) {
					write_spots.erase(it);
				}
			}

			//写测点数据，魔鬼数字
			for (auto & spot : write_spots) {
				board::SpotValueKE * sv = response->add_spots();
				sv->set_resource_id(spot->resource_id);
				sv->set_real_value(spot->ValueToString());
				sv->set_timestamp(spot->timestamp);
				sv->set_status(1);
			}

			return ret;
		}

		int CollectApp::GetDebug(const ResourceDebugID* request, GetDebugResp* response) {
			//定位到Agent
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::string logs;
			std::string & debugID = request->debug_id();
			int ret = agent->DebugConnection(resID, debugID, logs);
			if (ret != SUCCESS_X) {
				Error("{} agent DebugConnection {} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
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
			return 0;
		}

		int CollectApp::GetStatus(const ResourceIDs* request, GetStatusResp* response) {
			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(request, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			for (auto & a : agentToResIDs) {
				std::vector<std::shared_ptr<BoardStatus>> statuss;
				ret = a.first->GetStatus(a.second, statuss);
				if (ret != SUCCESS_X) {
					Error("{} agent GetStatus failed:{}",
							findNameByAgent(a.first), getErrMsg(ret));
					return ret;
				}

				//魔鬼数字，你懂的，一个月就要搞定采集重构！
				for (auto & status : statuss ) {
					board::BoardInfo * info = response->add_boards();
					info->set_resource_id(status->resource_id);
					info->set_name(status->name);
					info->set_is_collect(status->is_collect);
					if (status->error_code != SUCCESS_X) {
						info->set_status(31);
					} else if (!status->is_collect) {
						info->set_status(StopCollect);
					} else {
						info->set_status(status->status);
					}
					info->set_error_code(status->error_code);
				}
			}

			return ret;
		}

		int CollectApp::DelDevice(const ResourceIDs* request, Empty* response) {
			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(request, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			for (auto & pair : agentToResIDs) {
				//Agent接口设计没考虑批量接口，故只能循环，你懂的！
				for (auto resID : pair.second) {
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
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口，capture/status表示获取抓包状态
			std::string params;
			std::string res;
			int ret = agent->AdvanceRPC(resID, "capture/status", params, res);
			if (ret != SUCCESS_X) {
				Error("{} agent AdvanceRPC resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}
			if (res.empty()) {
				Error("{} agent AdvanceRPC resID:{} return null",
						findNameByAgent(agent), resID);
				return UNKNOW_ERROR;
			}

			//返回结果
			response->set_data(res);
			return ret;
		}

		int CollectApp::GetTaskCommand(const ResourceID* request, GetTaskCommandResp* response) {
			return 0;
		}

		int CollectApp::PostValue(const PostValueReq* request, PostValueResp* response) {
			return 0;
		}

		int CollectApp::PostValueKE(const PostValueReq* request, PostValueKEResp* response) {
			return 0;
		}

		int CollectApp::PostStatus(const PostStatusReq* request, Empty* response) {
			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int size = request->resource_id_size();
			for (int i = 0; i < size; ++i) {
				auto agent = findAgentByResourceID(request->resource_id(i));
				if (agent == nullptr) {
					return AGENT_BOARD_ERROR;
				}

				auto it = agentToResIDs.find(agent);
				if (it == agentToResIDs.end()) {
					agentToResIDs[agent] = std::vector<std::string>();
				} else {
					it->second.push_back(request->resource_id(i));
				}
			}

			//调用Agent接口
			int ret = 0;
			bool & is_collect = request->is_collect();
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
			std::string & spotID = request->resource_id();
			util::SplitString(spotID, '_', false, v);
			if (v.size() > 1) {
				boardID = v[0] + "_" + v[1];
			} else {
				Error("PostControl resource_id {} format err", spotID);
				return PARAMS_ERROR;
			}

			//定位Agent
			auto agent = findAgentByResourceID(boardID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口，已被variant折腾疯了！
			int ret = 0;
			if (request->has_int64Value()) {
				ret = agent->Control(boardID, spotID, request->int64Value());
			} else if (request->has_doubleValue()) {
				ret = agent->Control(boardID, spotID, request->doubleValue());
			} else if (request->has_stringValue()) {
				ret = agent->Control(boardID, spotID, request->stringValue());
			} else {
				Error("PostControl {} failed:value is not init", spotID);
				return PARAMS_ERROR;
			}

			if (ret != SUCCESS_X) {
				Error("{} agent Control {} failed:{}",
						findNameByAgent(agent), spotID, getErrMsg(ret));
			}
			return ret;
		}

		int CollectApp::PostDevice(const ResourceIDs* request, Empty* response) {
			//按Agent对测点分组
			std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> agentToResIDs;
			int ret = groupResourceIDsByAgent(request, agentToResIDs);
			if (ret != SUCCESS_X) {
				Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
				return ret;
			}

			//调用Agent接口
			for (auto & pair : agentToResIDs) {
				//Agent接口设计没考虑批量接口，故只能循环，你懂的！
				for (auto resID : pair.second) {
					//此处可优化为调用CMDB批量接口，时间紧任务重，老板每天除了看日报还要看git提交代码，你敢想？
					ret = updateBoard(resID, pair.first);
					if (ret == RESOURCE_GET_ERROR) { //获取CMDB信息失败，重试
						if (!updateFailQueue_->TryPush(resID)) { //队列满，需检查CMDB服务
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
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//构造参数
			std::string params, res;
			int & status = request->status();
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
				Error("PostTask status:{} failed:wrong params", status);
				return PARAMS_ERROR;
			}

			if (ret != SUCCESS_X) {
				Error("{} agent AdvanceRPC {} {} failed:{}",
						findNameByAgent(agent), resID, params, getErrMsg(ret));
			}
			return ret;
		}

		int CollectApp::PostDriverSetting(const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			return 0;
		}

		int CollectApp::PostDriverDebug(const PostDriverDebugReq* request, Empty* response) {
			//定位Agent
			std::string & resID = request->debug_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			int ret = 0;
			bool is_collect = false;
			if (request->status() == 1) {//魔鬼数字，你懂的，一个月就要搞定采集重构！
				std::string res;
				ret = agent->PrivateOperate(resID, false, "SetDebug", request->commands(), res);
				if (ret != SUCCESS_X) {
					Error("{} agent PrivateOperate {} failed:{}",
							findNameByAgent(agent), resID, getErrMsg(ret));
					return ret;
				}
				is_collect = true;
			}

			//改变采集状态
			std::vector<std::string> resource_list{resID};
			ret = agent->ChangeCollectStatus(resource_list, is_collect);
			if (ret != SUCCESS_X) {
				Error("{} agent ChangeCollectStatus {} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
			}
			return ret;
		}

		int CollectApp::GetDriverDebug(const ResourceDebugID* request, GetDriverDebugResp* response) {
			//定位Agent
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::vector<std::shared_ptr<CommandLogInfo>> logs;
			int ret = agent->Debug(resID, request->debug_id(), logs);
			if (ret != SUCCESS_X) {
				Error("{} agent Debug {} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
				return ret;
			}
			std::vector<std::string> resource_list{resID};
			std::vector<std::shared_ptr<BoardStatus>> statuss;
			ret = agent->GetStatus(resource_list, statuss);
			if (ret != SUCCESS_X) {
				Error("{} agent GetStatus {} failed:{}",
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
		}

		int CollectApp::PostDevicePrivate(const PostDevicePrivateReq* request, CommonMsg* response) {
			//定位Agent
			std::string & resID = request->resource_id();
			auto agent = findAgentByResourceID(resID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}

			//调用Agent接口
			std::string res;
			int ret = agent->PrivateOperate(resID, false, request->operate(), request->data(), res);
			if (ret != SUCCESS_X) {
				Error("{} agent PrivateOperate {} {} {} failed:{}",
						findNameByAgent(agent), resID, request->operate(), request->data(), getErrMsg(ret));
				return ret;
			}

			//返回结果
			response->set_data(res);
			return ret;
		}

		int CollectApp::GetConfigUI(const Empty* request, CommonMsg* response) {
			int ret = 0;
			//std::string configUI;
			//std::string res;

			////遍历Agent，调用接口获取ConfigUI
			//for (auto & na : nameToAgent_) {
			//	ret = na.second->GetConfigUI(configUI);
			//	if (ret != SUCCESS_X) {
			//		Error("{} agent GetConfigUI failed:{}",
			//				na.first, getErrMsg(ret));
			//		return ret;
			//	}

			//	//构建ConfigUI结构，前后端协商后调整
			//	res += configUI;
			//}

			////返回结果
			//response->set_data(res);
			return ret;
		}

		int CollectApp::PushValue(const PushValueReq* request, Empty* response) {
			//将请求序列化成字符串，由下游处理器的订阅者理解data格式
			std::string data;
			if (!request->SerializeToString(&data)) {
				Error("SerializeToString failed");
				return PROTOBUF_SERIAL_ERROR;
			}

			//将数据发送给下游的处理器，传入队列名和数据
			int ret = processor_->Publish(cfg_->processQueue.pushValueQueue, data);
			if (ret != SUCCESS_X) {
				Error("Publish to processor failed:{}", getErrMsg(ret));
			}

			return ret;
		}

		bool CollectApp::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
			//构造请求参数
			PushValueReq request;
			int ret = SpotValue_Agent2Proto(bv, request.mutable_board());
			if (ret != SUCCESS_X) {
				Error("SpotValue_Agent2Proto SpotValue:{} failed:{}", bv, getErrMsg(ret));
				return false;
			}
			for (auto & value : svs) {
				int ret = SpotValue_Agent2Proto(value, request.add_spots());
				if (ret != SUCCESS_X) {
					Error("SpotValue_Agent2Proto SpotValue:{} failed:{}", value, getErrMsg(ret));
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
			for (int i = 0; i < sizel ++i) {
				ids[i] = request->resource_id(i);
			}

			//调用接口
			std::vector<SpotValue> svs;
			if (!PullValue(ids, svs)) {
				return UNKNOW_ERROR;
			}

			//构造返回结果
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

		bool CollectApp::addBoard(const std::shared_ptr<resource::IBoardItem> &board) {
			//从CMDB获取的设备配置信息转成Agent内部结构
			BoardInfo boardInfo;
			int ret = resource::BoardItemToBoardInfo(board, boardInfo);
			if (ret != SUCCESS_X) {
				Error("BoardItemToBoardInfo resID:{} failed:{}", board->GetResourceID(), getErrMsg(ret));
				return false;
			}

			//根据协议类型确定采集代理名称
			std::string board_agent_name;
			if (!pluginMgr_->GetAgentName(boardInfo.protocol, board_agent_name)) {
				Error("GetAgentName protocol:{} failed", boardInfo.protocol);
				return false;
			}

			//找到对应采集代理的配置
			AgentConf * conf = pluginMgr_->GetAgentConf(board_agent_name);
			if (conf == nullptr) {
				Error("GetAgentConf cannot find AgentConf of {}", board_agent_name);
				return false;
			}

			//driver字段无法从CMDB获取，尴尬！
			boardInfo.driver = conf->plugin;

			//如果采集代理未创建，则创建采集代理并初始化
			std::shared_ptr<Agent> agent;
			{
				std::lock_guard<co_mutex> lock(nameToAgentLock_);
				auto it = nameToAgent_.find(board_agent_name);
				if (it == nameToAgent_.end()) {
					//创建采集代理
					if (!pluginMgr_->CreateAgent(board_agent_name, agent)) {
						Error("CreateAgent agentName:{} failed", board_agent_name);
						return false;
					}
					Info("CreateAgent agentName:{}", board_agent_name);

					//创建数据中转站并初始化
					IPlatform * pl;
					if (conf->path == "local") {
						DataTransitLocal * dt = DataTransitLocal::Instance();
						dt->Init(this, &(cfg_->datatransit));
						pl = dt;
					} else if (conf->path == "remote") {
						DataTransitRemote * dt = DataTransitRemote::Instance();
						dt->Init(this, &(cfg_->datatransit));
						pl = dt;
					} else {
						Error("create {} datatransit failed:path is not local or remote", conf->path);
						return false;
					}

					//初始化采集代理
					if (agent->InitDrv(pl) != SUCCESS_X) {
						Error("InitDrv agentName:{} failed", board_agent_name);
						return false;
					}
					Info("InitDrv agentName:{}", board_agent_name);

					nameToAgent_[board_agent_name] = agent;
					agentToName_[agent] = board_agent_name;
				} else {
					agent = it->second;
				}
			}

			//采集代理添加设备并自动启动采集
			if (agent->AddBoard(boardInfo) != SUCCESS_X) {
				Error("AddBoard agentName:{} board:{} failed", board_agent_name, boardInfo);
				return false;
			} else {
				Info("AddBoard agentName:{} board:{}", board_agent_name, boardInfo);
				std::lock_guard<co_mutex> lock(resToAgentLock_);
				auto it = resToAgent_.find(boardInfo.resource_id);
				if (it == resToAgent_.end()) {
					resToAgent_[boardInfo.resource_id] = agent;
				} else if (it->second != agent) {//不允许同一设备加载到多个采集代理
					Error("AddBoard {} to {} but added to {} before",
							boardInfo, board_agent_name, findNameByAgent(it->second));
					return false;
				}
			}

			return true;
		}

		int CollectApp::updateBoard(const std::string &resID, std::shared_ptr<Agent> agent) {
			if (agent == nullptr) {
				//根据设备ID找Agent
				agent = findAgentByResourceID(resID);
				if (agent == nullptr) {
					Error("updateBoard resID:{} failed:cannot find agent", resID);
					return NOT_EXIST_ERROR;
				}
			}

			//定位采集代理名
			std::string board_agent_name = findNameByAgent(agent);
			if (board_agent_name.empty()) {
				Error("updateBoard cannot find name by agent");
				return NOT_EXIST_ERROR;
			}

			//获取CMDB信息
			std::shared_ptr<resource::IBoardItem> bi;
			bi = resource::ResourceHelper::getHelper().getResource()->QueryBoardByResourceID(resID);
			if (bi == nullptr) {
				Error("updateBoard resID:{} failed:{}",
						resID, getErrMsg(RESOURCE_GET_ERROR));
				return RESOURCE_GET_ERROR;
			}

			//将CMDB设备配置信息转换成Agent内部结构
			BoardInfo boardinfo;
			ret = BoardItemToBoardInfo(bi, boardinfo);
			if (ret != SUCCESS_X) {
				Error("updateBoard BoardItemToBoardInfo resID:{} failed:{}",
						resID, getErrMsg(ret));
				return ret;
			}

			//找到对应采集代理的配置
			AgentConf * conf = pluginMgr_->GetAgentConf(board_agent_name);
			if (conf == nullptr) {
				Error("GetAgentConf cannot find AgentConf of {}", board_agent_name);
				return NOT_EXIST_ERROR;
			}

			//driver字段无法从CMDB获取，尴尬！
			boardInfo.driver = conf->plugin;

			//调用Agent的更新设备接口
			ret = agent->UpdateBoard(boardinfo);
			if (ret != SUCCESS_X) {
				Error("{} agent updateBoard resID:{} failed:{}",
						findNameByAgent(agent), resID, getErrMsg(ret));
			}
			Info("{} agent updateBoard resID:{} success",
					findNameByAgent(agent), resID);
			return ret;
		}

		std::shared_ptr<Agent> CollectApp::findAgentByResourceID(const std::string &resourceID) {
			if (resourceID.empty()) {
				return nullptr;
			}

			std::lock_guard<co_mutex> lock(resToAgentLock_);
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

			std::lock_guard<co_mutex> lock(nameToAgentLock_);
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
					return AGENT_BOARD_ERROR;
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

		//int CollectApp::getTest(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<BoardTestResult>> test_res;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		ret = agent_mgr_.Test(resource_id, test_res);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}
		//		std::vector<Poco::JSON::Object> test_json;
		//		if (!test_res.empty()) {
		//			Poco::JSON::Object temp;
		//			temp.set("operate", "打开端口");
		//			temp.set("err_code", test_res[0]->error_code);
		//			if (test_res[0]->error_code == 0) {
		//				temp.set("err_msg", "正常");
		//			} else {
		//				temp.set("err_msg", "操作失败");
		//			}
		//			test_json.push_back(temp);
		//		}
		//		if (test_res.size() > 1) {
		//			Poco::JSON::Object temp;
		//			temp.set("operate", "收发命令");
		//			temp.set("err_code", test_res[1]->error_code);
		//			if (test_res[1]->error_code == 0) {
		//				temp.set("err_msg", "正常");
		//			} else {
		//				temp.set("err_msg", "操作失败");
		//			}
		//			test_json.push_back(temp);
		//		}
		//		resp_json.set("data", test_json);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getValue(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}
		//		std::vector<Poco::JSON::Object> json_spots;
		//		for (auto &spot:read_spots) {
		//			Poco::JSON::Object tmp;
		//			tmp.set("resource_id", spot->GetResource());
		//			tmp.set("value", spot->GetValue());
		//			tmp.set("time", spot->GetTimestamp());
		//			tmp.set("status", spot->GetStatus());
		//			json_spots.push_back(tmp);
		//			for (auto i = write_spots.begin(); i != write_spots.end(); i++) {
		//				if ((*i)->GetResource() == spot->GetResource()) {
		//					write_spots.erase(i);
		//					break;
		//				}
		//			}
		//		}
		//		for (auto &spot:write_spots) {
		//			Poco::JSON::Object tmp;
		//			tmp.set("resource_id", spot->GetResource());
		//			tmp.set("value", spot->GetValue());
		//			tmp.set("time", spot->GetTimestamp());
		//			json_spots.push_back(tmp);
		//		}

		//		std::string str;
		//		if (args.find("debug_id") != args.end()) {
		//			str = args.at("debug_id");
		//		}
		//		if (str.empty()) {
		//			str = std::to_string(std::time(nullptr));
		//		}
		//		resp_json.set("resource_id", resource_id);
		//		resp_json.set("version", "2.0");
		//		resp_json.set("debug_id", str);
		//		resp_json.set("spots", json_spots);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::postValue(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//	try {
		//		std::string resource_id;
		//		std::unordered_map<std::string, bool> resource_list;
		//		if (req_json.get("resource_id").isEmpty()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = req_json.get("resource_id").toString();
		//		if (!req_json.get("spots").isEmpty() && req_json.get("spots").isArray()) {
		//			Poco::DynamicStruct ds = req_json;
		//			for (int i = 0; i < ds["spots"].size(); i++) {
		//				if (!ds["spots"][i].toString().empty()) {
		//					resource_list[ds["spots"][i].toString()] = true;
		//				}
		//			}
		//		}
		//		ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}

		//		std::vector<Poco::JSON::Object> json_spots;
		//		for (auto &spot:read_spots) {
		//			if (resource_list.empty()) {
		//				break;
		//			}
		//			if (resource_list.find(spot->GetResource()) == resource_list.end()) {
		//				continue;
		//			}
		//			resource_list.erase(spot->GetResource());
		//			Poco::JSON::Object tmp;
		//			tmp.set("resource_id", spot->GetResource());
		//			tmp.set("value", spot->GetValue());
		//			tmp.set("time", spot->GetTimestamp());
		//			tmp.set("status", spot->GetStatus());
		//			json_spots.push_back(tmp);
		//		}
		//		resp_json.set("resource_id", resource_id);
		//		resp_json.set("spots", json_spots);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getValueKE(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}
		//		std::vector<Poco::JSON::Object> json_spots;
		//		for (auto &spot:read_spots) {
		//			Poco::JSON::Object tmp;
		//			if (v3_) {
		//				tmp.set("resource_id", resource_id + "_" + std::to_string(spot->GetID()));
		//			} else {
		//				tmp.set("resource_id", spot->GetResource());
		//			}
		//			tmp.set("real_value", spot->GetValue());
		//			tmp.set("timestamp", spot->GetTimestamp());
		//			tmp.set("status", spot->GetStatus());
		//			json_spots.push_back(tmp);
		//			for (auto i = write_spots.begin(); i != write_spots.end(); i++) {
		//				if ((*i)->GetResource() == spot->GetResource()) {
		//					write_spots.erase(i);
		//					break;
		//				}
		//			}
		//		}
		//		for (auto &spot:write_spots) {
		//			Poco::JSON::Object tmp;
		//			tmp.set("resource_id", spot->GetResource());
		//			tmp.set("real_value", spot->GetValue());
		//			tmp.set("timestamp", spot->GetTimestamp());
		//			tmp.set("status", 1);
		//			json_spots.push_back(tmp);
		//		}

		//		std::string str;
		//		if (args.find("debug_id") != args.end()) {
		//			str = args.at("debug_id");
		//		}
		//		if (str.empty()) {
		//			str = std::to_string(std::time(nullptr));
		//		}
		//		resp_json.set("resource_id", resource_id);
		//		resp_json.set("version", "2.0");
		//		resp_json.set("debug_id", str);
		//		resp_json.set("spots", json_spots);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::postValueKE(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//	try {
		//		std::string resource_id;
		//		std::unordered_map<std::string, bool> resource_list;
		//		if (req_json.get("resource_id").isEmpty()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = req_json.get("resource_id").toString();
		//		if (!req_json.get("spots").isEmpty() && req_json.get("spots").isArray()) {
		//			Poco::DynamicStruct ds = req_json;
		//			for (int i = 0; i < ds["spots"].size(); i++) {
		//				if (!ds["spots"][i].toString().empty()) {
		//					resource_list[ds["spots"][i].toString()] = true;
		//				}
		//			}
		//		}
		//		ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}

		//		std::vector<Poco::JSON::Object> json_spots;
		//		for (auto &spot:read_spots) {
		//			if (resource_list.empty()) {
		//				break;
		//			}
		//			if (resource_list.find(spot->GetResource()) == resource_list.end()) {
		//				continue;
		//			}
		//			resource_list.erase(spot->GetResource());
		//			Poco::JSON::Object tmp;
		//			if (v3_) {
		//				tmp.set("resource_id", resource_id + "_" + std::to_string(spot->GetID()));
		//			} else {
		//				tmp.set("resource_id", spot->GetResource());
		//			}
		//			tmp.set("real_value", spot->GetValue());
		//			tmp.set("timestamp", spot->GetTimestamp());
		//			tmp.set("status", spot->GetStatus());
		//			json_spots.push_back(tmp);
		//		}
		//		resp_json.set("resource_id", resource_id);
		//		resp_json.set("spots", json_spots);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id, debug_id;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<CommandLogInfo>> logs;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		if (args.find("debug_id") != args.end()) {
		//			debug_id = args.at("debug_id");
		//		}
		//		if (debug_id.empty()) {
		//			debug_id = std::to_string(std::time(nullptr));
		//		}
		//		ret = agent_mgr_.Debug(resource_id, debug_id, logs);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}

		//		std::vector<Poco::JSON::Object> json_commands;
		//		for (auto &cmd:logs) {
		//			Poco::JSON::Object json_cmd;
		//			json_cmd.set("command_id", cmd->command_id);
		//			json_cmd.set("error_code", cmd->error_code);
		//			if (kErrorMessage.find(cmd->error_code) != kErrorMessage.end()) {
		//				json_cmd.set("error_msg", kErrorMessage.at(cmd->error_code));
		//			} else {
		//				json_cmd.set("error_msg", "unknown");
		//			}
		//			std::vector<Poco::JSON::Object> json_interact;
		//			for (auto &content:cmd->content) {
		//				Poco::JSON::Object tmp;
		//				tmp.set("packet", content);
		//				json_interact.push_back(tmp);
		//			}
		//			json_cmd.set("interact", json_interact);
		//			std::vector<Poco::JSON::Object> json_spots;
		//			for (auto &spot:cmd->spots) {
		//				if (spot->spot == nullptr) {
		//					continue;
		//				}
		//				Poco::JSON::Object tmp;
		//				if (v3_) {
		//					tmp.set("resource_id", resource_id + "_" + std::to_string(spot->spot->GetID()));
		//				} else {
		//					tmp.set("resource_id", spot->spot->GetResource());
		//				}
		//				tmp.set("name", spot->spot->GetName());
		//				tmp.set("value", spot->ValueToString());
		//				tmp.set("status", spot->spot->GetStatus());
		//				json_spots.push_back(tmp);
		//			}
		//			json_cmd.set("spots", json_spots);
		//			json_commands.push_back(json_cmd);
		//		}
		//		resp_json.set("resource_id", resource_id);
		//		resp_json.set("version", "2.0");
		//		resp_json.set("debug_id", debug_id);
		//		resp_json.set("commands", json_commands);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getSpot(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}

		//		std::vector<Poco::JSON::Object> json_spots;
		//		for (auto &spot:read_spots) {
		//			Poco::JSON::Object tmp;
		//			if (v3_) {
		//				tmp.set("resource_id", resource_id + "_" + std::to_string(spot->GetID()));
		//			} else {
		//				tmp.set("resource_id", spot->GetResource());
		//			}
		//			tmp.set("name", spot->GetName());
		//			tmp.set("access", "r");
		//			for (auto i = write_spots.begin(); i != write_spots.end(); i++) {
		//				if ((*i)->GetResource() == spot->GetResource()) {
		//					tmp.set("access", "rw");
		//					write_spots.erase(i);
		//					break;
		//				}
		//			}
		//			json_spots.push_back(tmp);
		//		}
		//		for (auto &spot:write_spots) {
		//			Poco::JSON::Object tmp;
		//			tmp.set("resource_id", spot->GetResource());
		//			tmp.set("name", spot->GetName());
		//			tmp.set("access", "w");
		//			json_spots.push_back(tmp);
		//		}
		//		resp_json.set("resource_id", resource_id);
		//		resp_json.set("spots", json_spots);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getStatus(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::vector<std::string> resource_list;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<Poco::JSON::Object> json_data;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		auto params = args.at("resource_id");
		//		xbrother::util::SplitString(params, ',', false, resource_list);
		//		for (auto &resource_id:resource_list) {
		//			std::shared_ptr<BoardStatus> info = std::make_shared<BoardStatus>();
		//			agent_mgr_.GetStatus(resource_id, info);
		//			Poco::JSON::Object board_info;
		//			board_info.set("resource_id", info->resource_id);
		//			board_info.set("name", info->name);
		//			board_info.set("is_collect", info->is_collect);
		//			if (info->error_code != SUCCESS_X) {
		//				board_info.set("status", 31);
		//			} else if (!info->is_collect) {
		//				board_info.set("status", 30);
		//			} else {
		//				board_info.set("status", info->status);
		//			}
		//			board_info.set("error_code", info->error_code);
		//			json_data.push_back(board_info);
		//		}
		//		ret = SUCCESS_X;
		//		resp_json.set("data", json_data);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::postStatus(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		std::vector<std::string> resource_list;
		//		bool is_collect = false;

		//		Poco::DynamicStruct ds = req_json;
		//		if (!ds.empty() && ds["resource_id"].isArray()) {
		//			for (int i = 0; i < ds["resource_id"].size(); i++) {
		//				resource_list.push_back(ds["resource_id"][i]);
		//			}
		//		} else {
		//			if (!req_json.get("resource_id").isEmpty()) {
		//				resource_list.push_back(req_json.get("resource_id").toString());
		//			}
		//		}
		//		if (!req_json.get("is_collect").isEmpty()) {
		//			is_collect = atoi(req_json.get("is_collect").toString().c_str()) != 0;
		//		}
		//		for (auto &id:resource_list) {
		//			agent_mgr_.ChangeCollectStatus(id, is_collect);
		//		}
		//		ret = SUCCESS_X;
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::postControl(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		std::string resource_id, spot_id, value;
		//		if (req_json.get("resource_id").isEmpty() || req_json.get("value").isEmpty()) {
		//			return PARAMS_ERROR;
		//		}
		//		spot_id = req_json.get("resource_id").toString();
		//		std::vector<std::string> str_list;
		//		xbrother::util::SplitString(spot_id, '_', false, str_list);
		//		if (str_list.size() > 1) {
		//			resource_id += str_list[0] + "_" + str_list[1];
		//		}
		//		value = req_json.get("value").toString();

		//		ret = agent_mgr_.Control(resource_id, spot_id, value);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::postDevice(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		std::vector<std::string> resource_list;
		//		Poco::DynamicStruct ds = req_json;
		//		if (!ds.empty() && ds["resource_id"].isArray()) {
		//			for (int i = 0; i < ds["resource_id"].size(); i++) {
		//				resource_list.push_back(ds["resource_id"][i]);
		//			}
		//		} else {
		//			if (!req_json.get("resource_id").isEmpty()) {
		//				resource_list.push_back(req_json.get("resource_id").toString());
		//			}
		//		}

		//		for (auto &resource_id:resource_list) {
		//			agent_mgr_.Update(resource_id);
		//		}
		//		ret = SUCCESS_X;
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::deleteDevice(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id;
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		std::vector<string> v;
		//		xbrother::util::SplitString(resource_id, ',', false, v);
		//		for (auto d : v) {
		//			Infof("%s resource_id: %s", __FUNCTION__, d.c_str());
		//			agent_mgr_.Delete(d);
		//		}
		//		ret = SUCCESS_X;
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getTask(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id;
		//	std::string res;
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");
		//		ret = agent_mgr_.PrivateOperate(resource_id, false, "PacketCapture", "", res);
		//		if (res.empty()) {
		//			ret = UNKNOW_ERROR;
		//		}
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return 99;
		//		}

		//		std::unordered_map<std::string, std::string> kv;
		//		xbrother::util::SplitStringToMap(res, ';', '=', kv);

		//		resp_json.set("resource_id", resource_id);
		//		if (kv.find("ip") != kv.end()) {
		//			resp_json.set("ip", kv["ip"]);
		//			if (kv.find("port") != kv.end()) {
		//				resp_json.set("port", atoi(kv["port"].c_str()));
		//			}
		//			if (kv.find("duration") != kv.end()) {
		//				resp_json.set("duration", atoi(kv["duration"].c_str()));
		//			}
		//			if (kv.find("status") != kv.end()) {
		//				resp_json.set("status", atoi(kv["status"].c_str()));
		//			}
		//			resp_json.set("commands", kv["commands"]);
		//		} else {
		//			if (kv.find("file_size") != kv.end()) {
		//				resp_json.set("file_size", atoi(kv["file_size"].c_str()));
		//			} else {
		//				resp_json.set("file_size", 10);
		//			}
		//			if (kv.find("commands") != kv.end()) {
		//				resp_json.set("command_id", kv["commands"]);
		//			} else {
		//				resp_json.set("command_id", "");
		//			}
		//			if (kv.find("status") != kv.end()) {
		//				resp_json.set("status", atoi(kv["status"].c_str()));
		//			} else {
		//				resp_json.set("status", 0);
		//			}
		//		}
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getTaskExport(const map<string, string> &args, Poco::JSON::Object &resp_json, string &err_msg) {
		//	string resource_id;
		//	string res;
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("resource_id");

		//		if (args.find("path") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		string downloadDir = args.at("path");

		//		string path = getDebugLogDir();
		//		if (path == "") {
		//			return PARAMS_ERROR;
		//		}
		//		string pcFile = path + resource_id;
		//		if (access(pcFile.c_str(), F_OK) == 0) {
		//			string cmd = "cd " + path + " && tar -czf " + resource_id + ".tgz " + resourceid;
		//			system(cmd.c_str());
		//			pcFile += ".tgz";
		//			if (access(downloadDir.c_str(), F_OK) != 0) {
		//				cmd = "mkdir -p " + downloadDir;
		//				system(cmd.c_str());
		//			}
		//			cmd = "mv -f " + pcFile + " " + downloadDir;
		//			system(cmd.c_str());
		//			resp_json.set("filename", string(resource_id + ".tgz"));
		//		} else {
		//			return PARAMS_ERROR;
		//		}
		//		return SUCCESS_X;
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::postTask(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		std::string resource_id, params, res;
		//		if (req_json.get("resource_id").isEmpty()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = req_json.get("resource_id").toString();
		//		if (req_json.get("ip").isEmpty()) {
		//			for (auto &item: {"file_size", "commands", "status"}) {
		//				if (!req_json.get(item).isEmpty()) {
		//					params += item;
		//					params += "=" + req_json.get(item).toString() + ";";
		//				}
		//			}

		//			string path = getDebugLogDir();
		//			if (path == "") {
		//				return PARAMS_ERROR;
		//			}
		//			if (access(path.c_str(), F_OK) != 0) {
		//				string cmd = "mkdir -p " + path;
		//				system(cmd.c_str());
		//			}
		//			params += "file_path=" + path + resource_id;
		//		} else {
		//			for (auto &item: {"ip", "port", "duration", "commands", "status"}) {
		//				if (!req_json.get(item).isEmpty()) {
		//					params += item;
		//					params += "=" + req_json.get(item).toString() + ";";
		//				}
		//			}
		//		}

		//		ret = agent_mgr_.PrivateOperate(resource_id, false, "PacketCapture", params, res);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//		}
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//int CollectApp::getTaskCommand(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//	std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//	try {
		//		if (args.find("resource_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		auto resource_id = args.at("resource_id");
		//		ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
		//		if (ret != SUCCESS_X) {
		//			set_error(ret, err_msg);
		//			return ret;
		//		}

		//		read_spots.sort([](const shared_ptr<xbrother::publisher::ISpotInfo> &a,
		//					const shared_ptr<xbrother::publisher::ISpotInfo> &b) {
		//				return a->GetCommandID() < b->GetCommandID();
		//				});
		//		std::vector<Poco::JSON::Object> json_spots;
		//		std::vector<std::string> spot_name_list;
		//		int current_command_id = read_spots.empty() ? -1 : read_spots[0]->GetCommandID();
		//		for (auto &spot:read_spots) {
		//			if (current_command_id == spot->GetCommandID()) {
		//				spot_name_list.push_back(spot->GetName());
		//				continue;
		//			}
		//			Poco::JSON::Object tmp;
		//			tmp.set("id", current_command_id);
		//			tmp.set("access", "read");
		//			tmp.set("desc", "读命令" + std::to_string(current_command_id));
		//			tmp.set("spots", spot_name_list);
		//			json_spots.push_back(tmp);

		//			current_command_id = spot->GetCommandID();
		//			spot_name_list.clear();
		//			spot_name_list.push_back(spot->GetName());
		//		}
		//		if (current_command_id != -1) {
		//			Poco::JSON::Object tmp;
		//			tmp.set("id", current_command_id);
		//			tmp.set("access", "read");
		//			tmp.set("desc", "读命令" + std::to_string(current_command_id));
		//			tmp.set("spots", spot_name_list);
		//			json_spots.push_back(tmp);
		//		}

		//		for (auto &spot:write_spots) {
		//			spot_name_list.clear();
		//			current_command_id = spot->GetCommandID();
		//			spot_name_list.push_back(spot->GetName());

		//			Poco::JSON::Object tmp;
		//			tmp.set("id", current_command_id);
		//			tmp.set("access", "write");
		//			tmp.set("desc", "写命令" + std::to_string(current_command_id));
		//			tmp.set("spots", spot_name_list);
		//			json_spots.push_back(tmp);
		//		}

		//		resp_json.set("commands", json_spots);
		//	} catch (...) {

		//	}
		//	return ret;
		//}

		//void CollectApp::set_error(int ret, std::string &err_msg) {
		//	if (kErrorMessage.find(ret) != kErrorMessage.end()) {
		//		err_msg = kErrorMessage.at(ret);
		//	} else {
		//		err_msg = "unknown";
		//	}
		//}

		//void CollectApp::registry_api() {
		//	context_->RegisterApi("/test", std::bind(&CollectApp::getTest, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/value", std::bind(&CollectApp::getValue, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/collect/value", std::bind(&CollectApp::getValueKE, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/debug", std::bind(&CollectApp::getDebug, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/info", std::bind(&CollectApp::getSpot, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/status", std::bind(&CollectApp::getStatus, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/delete",
		//			std::bind(&CollectApp::deleteDevice, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/task", std::bind(&CollectApp::getTask, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/task/export", std::bind(&CollectApp::getTaskExport, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/task/command",
		//			std::bind(&CollectApp::getTaskCommand, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));

		//	context_->RegisterApi("/value", std::bind(&CollectApp::postValue, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/collect/value", std::bind(&CollectApp::postValueKE, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/status",
		//			std::bind(&CollectApp::postStatus, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/control",
		//			std::bind(&CollectApp::postControl, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/update",
		//			std::bind(&CollectApp::postDevice, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/task", std::bind(&CollectApp::postTask, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/driver/setting",
		//			std::bind(&CollectApp::postDriverSetting, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/driver/debug",
		//			std::bind(&CollectApp::postDriverDebug, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/driver/debug",
		//			std::bind(&CollectApp::getDriverDebug, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//	context_->RegisterApi("/device/private", std::bind(&CollectApp::postDevicePrivate, this, std::placeholders::_1, std::placeholders::_2,
		//				std::placeholders::_3));
		//}

		//int
		//	CollectApp::postDriverSetting(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//		int ret = UNKNOW_ERROR;
		//		try {
		//			std::unordered_map<std::string, std::string> info;
		//			for (auto &item: {"board_type", "transfer", "protocol"}) {
		//				if (req_json.get(item).isEmpty()) {
		//					return PARAMS_ERROR;
		//				}
		//				info[item] = req_json.get(item).toString();
		//			}
		//			if (req_json.get("limit_interval").isEmpty()) {
		//				info["limit_interval"] = "1000";
		//			} else {
		//				Infof("%s limit: %s", __FUNCTION__, req_json.get("limit_interval").toString().c_str());
		//				info["limit_interval"] = req_json.get("limit_interval").toString();
		//			}
		//			info["is_collect"] = "0";
		//			{
		//				std::lock_guard<std::mutex> lock(lock_);
		//				++count_;
		//				info["resource_id"] = "d_" + std::to_string(count_);
		//			}
		//			xbrother::resource::ResourceHelper::getHelper().getResource()->AddBoard(info);
		//			if (!agent_mgr_.SyncUpdate(info["resource_id"])) {
		//				return PARAMS_ERROR;
		//			}
		//			//
		//			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
		//			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
		//			ret = agent_mgr_.GetSpots(info["resource_id"], read_spots, write_spots);
		//			if (ret != SUCCESS_X) {
		//				set_error(ret, err_msg);
		//				return ret;
		//			}
		//			read_spots.sort([](const std::shared_ptr<xbrother::publisher::ISpotInfo> &a,
		//						const std::shared_ptr<xbrother::publisher::ISpotInfo> &b) {
		//					return a->GetCommandID() < b->GetCommandID();
		//					});
		//			std::vector<Poco::JSON::Object> json_spots;
		//			std::vector<std::string> spot_name_list;
		//			int current_command_id = read_spots.empty() ? -1 : read_spots[0]->GetCommandID();
		//			for (auto &spot:read_spots) {
		//				if (current_command_id == spot->GetCommandID()) {
		//					spot_name_list.push_back(spot->GetName());
		//					continue;
		//				}
		//				Poco::JSON::Object tmp;
		//				tmp.set("id", current_command_id);
		//				tmp.set("desc", "读命令" + std::to_string(current_command_id));
		//				tmp.set("spots", spot_name_list);
		//				json_spots.push_back(tmp);

		//				current_command_id = spot->GetCommandID();
		//				spot_name_list.clear();
		//				spot_name_list.push_back(spot->GetName());
		//			}
		//			if (current_command_id != -1) {
		//				Poco::JSON::Object tmp;
		//				tmp.set("id", current_command_id);
		//				tmp.set("desc", "读命令" + std::to_string(current_command_id));
		//				tmp.set("spots", spot_name_list);
		//				json_spots.push_back(tmp);
		//			}
		//			resp_json.set("commands", json_spots);
		//			resp_json.set("debug_id", info["resource_id"]);
		//			resp_json.set("board_type", info["board_type"]);
		//		} catch (...) {

		//		}

		//		return ret;
		//	}

		//int CollectApp::postDriverDebug(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	int ret = UNKNOW_ERROR;
		//	try {
		//		std::string resource_id, params, res;
		//		if (req_json.get("debug_id").isEmpty()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = req_json.get("debug_id").toString();
		//		params = req_json.get("commands").toString();
		//		if (req_json.get("status").toString() == "1") {
		//			ret = agent_mgr_.PrivateOperate(resource_id, false, "SetDebug", params, res);
		//			if (ret != SUCCESS_X) {
		//				set_error(ret, err_msg);
		//			}
		//			ret = agent_mgr_.ChangeCollectStatus(resource_id, true);
		//		} else {
		//			agent_mgr_.ChangeCollectStatus(resource_id, false);
		//			ret = SUCCESS_X;
		//		}
		//	} catch (...) {

		//	}
		//	if (ret != SUCCESS_X) {
		//		err_msg = "驱动加载失败或端口被占用，请设置参数后重试。";
		//	}
		//	return ret;
		//}

		//int CollectApp::getDriverDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
		//		std::string &err_msg) {
		//	std::string resource_id, debug_id;
		//	int ret = UNKNOW_ERROR;
		//	std::vector<std::shared_ptr<CommandLogInfo>> logs;
		//	try {
		//		if (args.find("debug_id") == args.end()) {
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = args.at("debug_id");
		//		if (debug_id.empty()) {
		//			debug_id = std::to_string(std::time(nullptr));
		//		}
		//		std::vector<Poco::JSON::Object> debug_infos;
		//		bool end_flag = true;
		//		ret = agent_mgr_.Debug(resource_id, debug_id, logs);
		//		if (ret != SUCCESS_X) {
		//			Poco::JSON::Object json_info;
		//			std::vector<std::string> tmp_list;
		//			tmp_list.emplace_back("驱动加载失败或端口被占用，请设置参数后重试。");
		//			json_info.set("content", tmp_list);
		//			json_info.set("is_tip", true);
		//			json_info.set("has_error", false);
		//			json_info.set("error_msg", "");
		//			debug_infos.push_back(json_info);
		//		} else {
		//			for (auto &cmd:logs) {
		//				Poco::JSON::Object json_info;
		//				json_info.set("content", cmd->content);
		//				json_info.set("is_tip", cmd->command_id < 0);
		//				json_info.set("has_error", cmd->error_code != SUCCESS_X);
		//				if (kErrorMessage.find(cmd->error_code) != kErrorMessage.end()) {
		//					json_info.set("error_msg", std::to_string(cmd->error_code) + "  " + kErrorMessage.at(cmd->error_code));
		//				} else {
		//					json_info.set("error_msg", std::to_string(cmd->error_code) + "(unknown)");
		//				}
		//				debug_infos.push_back(json_info);
		//			}
		//			std::shared_ptr<BoardStatus> board_status_info = std::make_shared<BoardStatus>();
		//			agent_mgr_.GetStatus(resource_id, board_status_info);
		//			end_flag = !board_status_info->is_collect;
		//		}
		//		resp_json.set("debug_id", resource_id);
		//		resp_json.set("debug_info", debug_infos);
		//		resp_json.set("end", end_flag);

		//	} catch (...) {

		//	}
		//	return SUCCESS_X;
		//}

		//int CollectApp::postDevicePrivate(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
		//	using namespace Poco::JSON;
		//	using namespace Poco::Dynamic;
		//	using Poco::DynamicStruct;
		//	using Poco::DateTime;
		//	using Poco::DateTimeFormatter;
		//	int ret = XBOARD_AGENT_ERROR;
		//	string resource_id, operate_func, params, res;
		//	try {
		//		if (req_json.get("resource_id").isEmpty()) {
		//			set_error(ret, err_msg);
		//			return PARAMS_ERROR;
		//		}
		//		resource_id = req_json.get("resource_id").toString();
		//		operate_func = req_json.get("operate").toString();
		//		params = req_json.get("data").toString();
		//		ret = agent_mgr_.PrivateOperate(resource_id, false, operate_func, params, res);
		//	} catch (...) {
		//		Errorf("postDevicePrivate abnormal");
		//		return XBOARD_AGENT_ERROR;
		//	}

		//	if (ret != SUCCESS_X) {
		//		Errorf("PrivateOperate fail");
		//		return ret;
		//	}

		//	//如果res不为空，则将res转化为object后插入data字段
		//	if (res.size() > 0) {
		//		if (operate_func == "get_range") {
		//			Parser parser;
		//			Var result;
		//			result = parser.parse(res);
		//			Poco::JSON::Array::Ptr arr = result.extract<Poco::JSON::Array::Ptr>();
		//			resp_json.set("data", *arr);
		//		} else {
		//			Parser parser;
		//			parser.parse(res);
		//			Var result = parser.asVar();
		//			Object::Ptr object = result.extract<Object::Ptr>();
		//			resp_json.set("data", *object);
		//		}
		//	}
		//	return ret;
		//}

		//string CollectApp::getDebugLogDir() {
		//	char buffer[128] = {0};
		//	int rslt = readlink("/proc/self/exe", buffer, 128);
		//	if (rslt >= 0 && rslt < 128) {
		//		buffer[rslt] = '\0';
		//		for (int i = rslt; i >= 0; i--) {
		//			if (buffer[i] == '/') {
		//				buffer[i + 1] = '\0';
		//				break;
		//			}
		//		}
		//		return string(buffer) + "PacketCapture/";
		//	}

		//	return "";
		//}
	} //namespace xboard
} //namespace xbrother
