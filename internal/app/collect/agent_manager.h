/**
  @author zhangyongchang
  @date
  @description 文件描述
  */
#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <mutex>
#include <thread>
#include <list>

#include "lib/types/agent.h"
#include "resource/resource.h"

#include "plugin_manager.h"
#include "board_manager.h"
#include "group_manager.h"
#include "lib/util/config.h"

namespace xbrother {
	namespace xboard {
		struct AgentInfo {
			std::string GroupID;
			std::string TemplateName;
			std::shared_ptr<IAgent> Agent;
			std::vector<std::string> Resources;
		};

		enum AgentTaskType {
			kUpdateAT, kDeleteAT
		};

		struct AgentTask {
			AgentTaskType t;
			std::string resource_id;
		};

		class AgentManager {
			public:
				AgentManager();

				~AgentManager();

				bool Init(const xbrother::util::Config &cfg);

				bool Start();

				bool Stop();

				void Update(const std::string &resourceID);

				void Delete(const std::string &resourceID);

				int Control(const std::string &board_resourceID, const std::string &spot_resourceID, const std::string &value);

				int GetSpots(const std::string &board_resourceID,
						std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> &read_spots,
						std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> &write_spots);

				int Debug(const std::string &board_resourceID, const std::string &debug_id,
						std::vector<std::shared_ptr<CommandLogInfo>> &logs);

				int Test(const std::string &board_resourceID, std::vector<std::shared_ptr<BoardTestResult>> &res);

				int ChangeCollectStatus(const std::string &board_resourceID, bool is_collect);

				int GetStatus(const std::string &board_resourceID, std::shared_ptr<BoardStatus> &info);

				int PrivateOperate(const std::string &board_resourceID, bool is_extend, const std::string &operate_func,
						const std::string &params, std::string &res);

				bool SyncUpdate(const std::string &resource_id);
			protected:
				//update_lock_
				void doUpdate();

			private:
				//lock_
				bool addBoard(const std::shared_ptr<BoardResource> &board);

				//lock_
				bool deleteBoard(const std::string &resourceID);

				//lock_
				std::shared_ptr<AgentInfo> findAgentByResourceID(const std::string &resourceID);

				//update_lock_
				void addTask(const std::string &resourceID, AgentTaskType t);
				void addDoUpdateFailTask(const string &resourceID, AgentTaskType t);

				//no lock  agent.Resources iterator 失效
				void deleteDebug(std::shared_ptr<AgentInfo> agent);

			private:
				bool flag_;
				std::mutex lock_;
				std::mutex update_lock_;
				std::thread update_thread_;
				std::list<std::shared_ptr<AgentTask>> update_list_;
				std::vector<std::shared_ptr<AgentInfo>> agents_;
				BoardManager *boardMgr_;
				PluginManager *pluginMgr_;
				GroupManager *groupMgr_;

				//无锁
				void checkAgent();
		};
	} //namespace xboard
} //namespace xbrother
