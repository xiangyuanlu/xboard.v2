#include "agent_manager.h"

#include "lib/log/log.h"
#include "lib/types/error_code.h"
#include "lib/util/x_split.h"

namespace xbrother {
	namespace xboard {
		AgentManager::AgentManager() :
			boardMgr_(nullptr),
			groupMgr_(new GroupManager()),
			pluginMgr_(new PluginManager()),
			flag_(false) {

			}

		AgentManager::~AgentManager() {
			delete this->boardMgr_;
			delete this->groupMgr_;
			delete this->pluginMgr_;
		}

		bool AgentManager::Init(const xbrother::util::Config &cfg) {
			if (!this->groupMgr_->Init(cfg.GetString("agent_manager", "config_ui_path"))) {
				Errorf("group manager init failed");
				return false;
			}
			Infof("group init");
			if (!this->pluginMgr_->Init(cfg.GetString("agent_manager", "plugin_path"), cfg.GetString("protocol", "path"),
						cfg.GetString("plugin", "path"), cfg.GetString("plugin", "agents"))) {
				Errorf("plugin manager init failed");
				return false;
			}
			Infof("plugin init");
			boardMgr_ = new BoardManager();
			if (!this->boardMgr_->Init()) {
				Errorf("board manager init failed");
				return false;
			}
			Infof("board manager init");
			//加载设备
			std::vector<std::shared_ptr<BoardResource>> boards;
			boardMgr_->GetAllBoard(boards);
			if (boards.empty()) {
				Warnf("board empty");
				return true;
			}
			for (auto i = boards.begin(); i != boards.end(); i++) {
				Infof("update board %s", (*i)->ResourceID.c_str());
				//addBoard(*i);  //修改GU还原后重启时http获取设备数据失败，导致加载失败
				Update((*i)->ResourceID);
			}

			return true;
		}

		bool AgentManager::Start() {
			if (flag_) {
				return true;
			}
			flag_ = true;
			std::thread tm(&AgentManager::doUpdate, this);
			update_thread_.swap(tm);
			return true;
		}

		bool AgentManager::Stop() {
			for (auto &a: agents_) {
				a->Agent->Stop();
			}
			if (!flag_) {
				return true;
			}
			flag_ = false;
			update_thread_.join();
			return true;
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

		bool AgentManager::addBoard(const std::shared_ptr<BoardResource> &board) {
			bool need_check = false;
			//1，获取board的group id和对应的agent name
			std::string board_group_id;
			groupMgr_->GetGroupID(board->TransferParams, board->ResourceID, board_group_id);
			unordered_map<string, string> protocol_param;
			xbrother::util::SplitStringToMap(board->Protocol, ';', '=', protocol_param);
			if (protocol_param.find("protocol") == protocol_param.end()) {
				Errorf("cannot found protocol: %s", board->Protocol);
				return false;
			}
			string board_agent_name;
			pluginMgr_->getAgentName(protocol_param["protocol"], board_agent_name);
			Errorf("board protocol:%s, board_agent_name:%s", board->Protocol.c_str(), board_agent_name.c_str());

			//2，判断是否存在
			//查找各个agent下已有resourceID，如果找到，并且board的agent name与该agent一样，则将该resourceID对应内存中的原设备移除，进行重新创建
			std::lock_guard<std::mutex> lock(lock_);
			for (auto i = agents_.begin(); i != agents_.end(); i++) {
				bool found = false;
				for (auto j = (*i)->Resources.begin(); j != (*i)->Resources.end(); j++) {
					if (board->ResourceID == (*j)) {
						if (board_agent_name != (*i)->TemplateName) {
							Errorf("agent %s erase %s", (*i)->TemplateName.c_str(), board->ResourceID.c_str());
							(*i)->Resources.erase(j);
							(*i)->Agent->Delete(board->ResourceID);
							if ((*i)->Resources.empty()) {
								Errorf("agents erase %s, group: %s", (*i)->TemplateName.c_str(), board_group_id.c_str());
								(*i)->Agent->Stop();
								i = agents_.erase(i);
							}
							found = true;
							break;
						}

						if (board_group_id == (*i)->GroupID) {
							//删除原分组下的Debug实例
							deleteDebug(*i);
							(*i)->Agent->Update(board->ResourceID);
							Warnf("%s update to group(%s)", board->ResourceID.c_str(), (*i)->GroupID.c_str());
							return true;
						} else {
							//分组发生改变,从原分组删除，TODO 优先删除，而后Update?
							(*i)->Resources.erase(j);
							(*i)->Agent->Delete(board->ResourceID);
							need_check = true;
							Warnf("%s delete from group(%s)", board->ResourceID.c_str(), (*i)->GroupID.c_str());
							break;
						}
					}
				}
				if (found) {
					break;
				}
			}

			//检查agent列表，需要新增agent，还是将board更新进已有的agent中
			for (auto i = agents_.begin(); i != agents_.end(); i++) {
				if (board_group_id == (*i)->GroupID) {
					deleteDebug(*i);
					if ((*i)->Resources.empty()) {
						//采集设备为空，重新创建agent
						need_check = true;
						break;
					}
					if ((*i)->TemplateName == board_agent_name) {//找到该组下board->protocol对应的agent，直接将board更新到该agent
						(*i)->Agent->Update(board->ResourceID);
						(*i)->Resources.push_back(board->ResourceID);
						Warnf("%s update to group(%s)", board->ResourceID.c_str(), (*i)->GroupID.c_str());
						return true;
					} else {//该组下该agent的protocol与board不一致，继续寻找该组下其他agent
						Errorf("group %s agent %s skipped", board_group_id.c_str(), (*i)->TemplateName.c_str());
						continue;
					}
				}
			}
			if (need_check) {
				checkAgent();
			}
			//3,新创建
			std::shared_ptr<AgentInfo> agent = std::make_shared<AgentInfo>();
			agent->GroupID = board_group_id;
			agent->Resources.push_back(board->ResourceID);
			if (!pluginMgr_->CreateAgent(param["protocol"], agent->Agent, agent->TemplateName)) {
				Errorf("plugin mgr create agent fail: %s", agent->TemplateName.c_str());
				return false;
			}
			agent->Agent->Update(board->ResourceID);
			agent->Agent->Start();
			agents_.push_back(agent);
			Warnf("%s update to group(%s) & new agent(%s)", board->ResourceID.c_str(),
					agent->GroupID.c_str(), agent->TemplateName.c_str());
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

	} // namespace xboard
} // namespace xbrother
