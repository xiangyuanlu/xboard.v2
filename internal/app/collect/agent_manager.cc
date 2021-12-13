#include "collect.grpc.pb.h"



#include <mutex>

#include "agent_manager.h"

#include "pkg/cmdbapi/resource_helper.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"

#include "template/loadManage.h"
#include "protocol/protocol.h"
#include "parser/parser_func_manage.h"

using google::protobuf::Empty;
using collect::ResourceID;
using collect::TestResp;
using collect::ResourceDebugID;
using collect::GetValueResp;
using collect::GetDebugResp;
using collect::GetSpotResp;
using collect::GetStatusResp;
using collect::TaskInfo;
using collect::GetTaskExportReq;
using collect::GetTaskExportResp;
using collect::GetTaskCommandResp;
using collect::PostValueReq;
using collect::PostValueResp;
using collect::PostStatusReq;
using collect::PostControlReq;
using collect::PostDeviceReq;
using collect::PostDriverSettingReq;
using collect::PostDriverSettingResp;
using collect::PostDriverDebugReq;
using collect::GetDriverDebugResp;
using collect::PostDevicePrivateReq;
using collect::CommonMsg;


namespace xbrother {
	namespace xboard {
		AgentManager::AgentManager() : isV3_(false), pluginMgr_(new PluginManager()) {}

		AgentManager::~AgentManager() {
			delete this->pluginMgr_;
		}

		AgentManager& AgentManager::GetInstance() {
			static AgentManager mgr;
			return mgr;
		}

		bool AgentManager::Init(const std::shared_ptr<CollectConf> &cfg) {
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
			if (!loadManage::setTemplateDir(cfg_->tmpl.path, 60)) {
				Fatalf("template init failed");
				return false;
			}
			Info("template path:{}", cfg_->tmpl.path);

			//设置协议配置表目录
			if (!protocol::protocol::setTemplateDir(cfg_->protocol.path)) {
				Fatalf("protocol init failed");
				return false;
			}
			Info("protocol path:{}", cfg_->protocol.path);

			//加载编解码函数
			parser::parserManage::getParserManage().initMappingEncodeFunc();
			parser::parserManage::getParserManage().initMappingDecodeFunc();
			Infof("parser init");

			//初始化插件管理器
			if (!pluginMgr_->Init(cfg->agent_manager.plugin_path, cfg->protocol.path,
						cfg->plugin.path, cfg->plugin.agents)) {
				Errorf("plugin manager init failed");
				return false;
			}
			Infof("plugin init");

			//从CMDB获取所有设备
			std::shared_ptr<IBoardItems> bis;
			if (!resource::ResourceHelper::getHelper().getResource()->GetAllBoards(bis)) {
				Errorf("resource GetAllBoards failed");
				return false;
			}

			//启动采集代理，加载设备准备采集
			std::vector<std::shared_ptr<IBoardItem>> boards;
			bis->GetBoardItems(boards);
			for (auto &board : boards)
				if (addBoard(board)) {
					Info("init addBoard {}", board->GetResourceID());
				} else {
					Error("init addBoard {} failed", board->GetResourceID());
					return false;
				}
			}

			return true;
		}

		//释放掉采集代理
		void AgentManager::Destroy() {
			std::lock_guard<co_mutex> lock(nameToAgentsLock_);
			for (auto &agent: nameToAgents_) {
				if (!agent.second->Stop()) {
					Error("Stop agentName:{} failed", agent.first);
				} else {
					Info("Stop agentName:{}", agent.first);
				}
			}
		}

		void AgentManager::Update(const std::string &resourceID) {
			addTask(resourceID, kUpdateAT);
		}

		void AgentManager::Delete(const std::string &resourceID) {
			addTask(resourceID, kDeleteAT);
		}

		void AgentManager::doUpdate() {
			while (true) {
				if (!flag_) {
					break;
				}
				if (update_list_.empty()) {
					std::this_thread::sleep_for(std::chrono::milliseconds(500));
					continue;
				}
				std::shared_ptr<AgentTask> task = nullptr;
				try {
					{
						std::lock_guard<std::mutex> lock(update_lock_);
						if (!update_list_.empty()) {
							task = update_list_.front();
							update_list_.pop_front();
						}
					}
					if (task == nullptr) {
						continue;
					}
					if (!task->resource_id.empty() && task->resource_id[0] == 'd') {
						continue;
					}
					//Update
					if (task->t == kUpdateAT) {
						auto board = this->boardMgr_->GetBoardResource(task->resource_id);
						if (board == nullptr) {
							addDoUpdateFailTask(task->resource_id, kUpdateAT);
							//遇到http连接请求BoardResource，返回的body为空的问题，故在此sleep
							std::this_thread::sleep_for(std::chrono::milliseconds(500));
							Warnf("update board(%s) failed, can`t get info from cmdb", task->resource_id.c_str());
							continue;
						}
						addBoard(board);
						Infof("update board(%s) success", task->resource_id.c_str());
						continue;
					}

					//Delete
					if (task->t == kDeleteAT) {
						Infof("delete board %s", task->resource_id.c_str());
						deleteBoard(task->resource_id);
						continue;
					}

				} catch (...) {
					Errorf("update board(%s) failed", task == nullptr ? "unknown" : task->resource_id.c_str());
				}
			}
		}

		void AgentManager::addTask(const std::string &resourceID, AgentTaskType t) {
			bool find_flag = false;
			std::lock_guard<std::mutex> lock(update_lock_);
			for (auto i = update_list_.begin(); i != update_list_.end();) {
				if ((*i)->resource_id != resourceID) {
					i++;
					continue;
				}
				if ((*i)->t == t) {
					i++;
					find_flag = true;
					continue;
				}
				i = update_list_.erase(i);
			}
			if (!find_flag) {
				auto new_task = std::make_shared<AgentTask>();
				new_task->t = t;
				new_task->resource_id = resourceID;
				update_list_.push_back(new_task);
				Infof("update board %s", resourceID.c_str());
			}
		}

		void AgentManager::addDoUpdateFailTask(const string &resourceID, AgentTaskType t) {
			std::lock_guard<std::mutex> lock(update_lock_);
			for (auto i : update_list_) {
				if (i->resource_id == resourceID) {
					return;
				}
			}
			auto new_task = make_shared<AgentTask>();
			new_task->t = t;
			new_task->resource_id = resourceID;
			update_list_.push_back(new_task);
			Infof("update board %s", resourceID.c_str());
		}

		bool AgentManager::deleteBoard(const std::string &resourceID) {
			std::lock_guard<std::mutex> lock(lock_);
			for (auto &agent:agents_) {
				for (auto r = agent->Resources.begin(); r != agent->Resources.end(); r++) {
					if (resourceID == *r) {
						agent->Resources.erase(r);
						agent->Agent->Delete(resourceID);
						Warnf("board(%s) delete from group(%s)", resourceID.c_str(), agent->GroupID.c_str());
						checkAgent();
						return true;
					}
				}
			}
			return false;
		}

		//加载设备准备采集，如果未启动采集代理则启动采集代理
		bool AgentManager::addBoard(const std::shared_ptr<IBoardItem> &board) {
			//获取设备的协议类型
			std::unordered_map<std::string, std::string> protocol_param;
			xbrother::util::SplitStringToMap(board->GetProtocol(), ';', '=', protocol_param);
			if (protocol_param.find("protocol") == protocol_param.end()) {
				Error("cannot found protocol:{}", board->GetProtocol());
				return false;
			}

			//根据协议类型确定采集代理名称
			std::string board_agent_name;
			if (!pluginMgr_->getAgentName(protocol_param["protocol"], board_agent_name)) {
				Error("getAgentName protocol:{} failed", protocol_param["protocol"]);
				return false;
			}

			//如果采集代理未启动，则启动采集代理
			std::shared_ptr<IAgent> agent;
			{
				std::lock_guard<co_mutex> lock(nameToAgentsLock_);
				if (nameToAgents_.find(board_agent_name) == nameToAgents_.end()) {
					if (!pluginMgr_->CreateAgent(board_agent_name, agent)) {
						Error("CreateAgent agentName:{} failed", board_agent_name);
						return false;
					}
					Info("CreateAgent agentName:{}", board_agent_name);

					if (!agent->Start()) {
						Error("Start agentName:{} failed", board_agent_name);
						return false;
					}
					Info("Start agentName:{}", board_agent_name);

					nameToAgents_[board_agent_name] = agent;
				} else {
					agent = nameToAgents_[board_agent_name];
				}
			}

			//采集代理加载设备
			std::string resID = board->GetResourceID();
			if (!agent->Update(board)) {
				Error("Update agentName:{} board:{} failed", board_agent_name, resID);
				return false;
			} else {
				Info("Update agentName:{} board:{}", board_agent_name, board->GetResourceID());
				std::lock_guard<co_mutex> lock(resToAgentsLock_);
				auto i = resToAgents_.find(resID);
				if (i == resToAgents_.end()) {
					resToAgents[resID] = agent;
				} else if i->second != agent {//不允许同一设备加载到多个采集代理
					Error("cannot addBoard to multi agents");
					return false;
				}
			}

			return true;
		}

		void AgentManager::deleteDebug(std::shared_ptr<AgentInfo> agent){
			for (auto j = agent->Resources.begin(); j != agent->Resources.end(); ) {
				if (!(*j).empty() && (*j)[0] == 'd') {
					//添加新的设备时，删除存在的调试设备实例
					agent->Agent->Delete(*j);
					j = agent->Resources.erase(j);
					continue;
				}
				j++;
			}
		}

		void AgentManager::checkAgent() {
			for (auto i = agents_.begin(); i != agents_.end();) {
				int count = 0;
				for (auto j = (*i)->Resources.begin(); j != (*i)->Resources.end(); j++) {
					if((*j).find("0_") != string::npos) {
						count++;
					}
				}
				if (count == 0) {
					//TODO 可能有点久
					(*i)->Agent->Stop();
					i = agents_.erase(i);
				} else {
					i++;
				}
			}
		}

		std::shared_ptr<AgentInfo> AgentManager::findAgentByResourceID(const std::string &resourceID) {
			if (resourceID.empty()) {
				return nullptr;
			}
			std::lock_guard<std::mutex> lock(lock_);
			for (auto &agent:agents_) {
				for (const auto &id :agent->Resources) {
					if (resourceID == id) {
						return agent;
					}
				}
			}
			return nullptr;
		}

		int AgentManager::Control(const std::string &board_resourceID, const std::string &spot_resourceID,
				const std::string &value) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->Agent == nullptr ? AGENT_ERROR : agent->Agent->Control(board_resourceID, spot_resourceID, value);
		}

		int AgentManager::GetSpots(const std::string &board_resourceID,
				std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> &read_spots,
				std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> &write_spots) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->Agent == nullptr ? AGENT_ERROR : agent->Agent->GetSpots(board_resourceID, read_spots, write_spots);
		}

		int AgentManager::Debug(const std::string &board_resourceID, const std::string &debug_id,
				std::vector<std::shared_ptr<CommandLogInfo>> &logs) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->Agent == nullptr ? AGENT_ERROR : agent->Agent->Debug(board_resourceID, debug_id, logs);
		}

		int AgentManager::Test(const std::string &board_resourceID, std::vector<std::shared_ptr<BoardTestResult>> &res) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->Agent == nullptr ? AGENT_ERROR : agent->Agent->Test(board_resourceID, res);
		}

		int AgentManager::ChangeCollectStatus(const std::string &board_resourceID, bool is_collect) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (agent == nullptr) {
				Update(board_resourceID);
				return AGENT_BOARD_ERROR;
			}
			return agent->Agent == nullptr ? AGENT_ERROR : agent->Agent->ChangeCollectStatus(board_resourceID, is_collect);
		}

		int AgentManager::GetStatus(const std::string &board_resourceID, std::shared_ptr<BoardStatus> &info) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (info == nullptr) {
				return XBOARD_AGENT_ERROR;
			}
			if (agent == nullptr || agent->Agent == nullptr) {
				info->resource_id = board_resourceID;
				info->is_collect = false;
				info->error_code = XBOARD_AGENT_ERROR;
				info->status = 30;
				return SUCCESS_X;
			}
			return agent->Agent->GetStatus(board_resourceID, info);
		}

		int AgentManager::PrivateOperate(const std::string &board_resourceID, bool is_extend, const std::string &operate_func,
				const std::string &params, std::string &res) {
			auto agent = findAgentByResourceID(board_resourceID);
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->Agent == nullptr ? AGENT_ERROR : agent->Agent->PrivateOperate(board_resourceID, is_extend, operate_func,
					params, res);
		}

		bool AgentManager::SyncUpdate(const std::string &resource_id) {
			auto board = this->boardMgr_->GetBoardResource(resource_id);
			if (board == nullptr) {
				Warnf("update board(%s) failed, can`t get info from cmdb", resource_id.c_str());
				return false;
			}
			return addBoard(board);
		}




		int AgentManager::GetTest(const ResourceID* request, TestResp* response) {
			auto agent = findAgentByResourceID(request->resource_id());
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->GetTest(request, response);
		}

		int AgentManager::GetValue(const ResourceDebugID* request, GetValueResp* response) {
			auto agent = findAgentByResourceID(request->resource_id());
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->GetValue(request, response);
		}

		int AgentManager::GetValueKE(const ResourceDebugID* request, GetValueResp* response) {
			auto agent = findAgentByResourceID(request->resource_id());
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->GetValue(request, response);
		}

		int AgentManager::GetDebug(const ResourceDebugID* request, GetDebugResp* response) {
			auto agent = findAgentByResourceID(request->resource_id());
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->GetDebug(request, response);
		}

		int AgentManager::GetSpot(const ResourceID* request, GetSpotResp* response) {
			auto agent = findAgentByResourceID(request->resource_id());
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->GetValue(request, response);
		}

		int AgentManager::GetStatus(const ResourceID* request, GetStatusResp* response) {
			auto agent = findAgentByResourceID(request->resource_id());
			if (agent == nullptr) {
				return AGENT_BOARD_ERROR;
			}
			return agent->GetStatus(request, response);
		}

		int AgentManager::DelDevice(const ResourceID* request, Empty* response) {
			std::string resID = request->resource_id();
			std::lock_guard<co_mutex> lock(resToAgentsLock_);
			auto i = resToAgents_.find(resID);
			if (i == resToAgents_.end()) {
				Error("cannot found board:{} in resToAgents", resID);
				return NOT_EXIST_ERROR;
			}
			i->second->Delete(resID);
			resToAgents_.erase(i);
			return SUCCESS_X;
		}

		int AgentManager::GetTask(const ResourceID* request, TaskInfo* response) {
			return int::OK;
		}

		int AgentManager::GetTaskExport(const GetTaskExportReq* request, GetTaskExportResp* response) {
			return int::OK;
		}

		int AgentManager::GetTaskCommand(const ResourceID* request, GetTaskCommandResp* response) {
			return int::OK;
		}

		int AgentManager::PostValue(const PostValueReq* request, PostValueResp* response) {
			return int::OK;
		}

		int AgentManager::PostValueKE(const PostValueReq* request, PostValueResp* response) {
			return int::OK;
		}

		int AgentManager::Postint(const PostintReq* request, Empty* response) {
			return int::OK;
		}

		int AgentManager::PostControl(const PostControlReq* request, Empty* response) {
			return int::OK;
		}

		int AgentManager::PostDevice(const PostDeviceReq* request, Empty* response) {
			return int::OK;
		}

		int AgentManager::PostTask(const TaskInfo* request, Empty* response) {
			return int::OK;
		}

		int AgentManager::PostDriverSetting(const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			return int::OK;
		}

		int AgentManager::PostDriverDebug(const PostDriverDebugReq* request, Empty* response) {
			return int::OK;
		}

		int AgentManager::GetDriverDebug(const ResourceDebugID* request, GetDriverDebugResp* response) {
			return int::OK;
		}

		int AgentManager::PostDevicePrivate(const PostDevicePrivateReq* request, CommonMsg* response) {
			return int::OK;
		}

	}
}




	} // namespace xboard
} // namespace xbrother
