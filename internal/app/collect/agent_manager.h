#pragma once

#include "internal/pkg/config/collectconf.h"
#include "internal/app/collect/drivers/agent.h"

#include "pkg/cmdbapi//resource.h"

#include "third_party/libgo/libgo/coroutine.h"

#include "plugin_manager.h"

#include <unordered_map>


#include <string>
#include <vector>
#include <memory>
#include <thread>
#include <list>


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
				AgentManger(const AgentManger &) = delete;
				AgentManger &operator=(const AgentManger &) = delete;
				static AgentManager& GetInstance();

			public:
				bool Init(const std::shared_ptr<CollectConf> &cfg);

				void Destroy();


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
				//添加或更新设备的具体实现
				bool addBoard(const std::shared_ptr<IBoardItem> &board);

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
				bool isV3_;
				PluginManager *pluginMgr_;
				std::unordered_map<std::string, std::shared_ptr<IAgent>> nameToAgents_;
				std::unordered_map<std::string, std::shared_ptr<IAgent>> resToAgents_;
				co_mutex nameToAgentsLock_, resToAgentsLock_;

				bool flag_;
				std::mutex update_lock_;
				std::thread update_thread_;
				std::list<std::shared_ptr<AgentTask>> update_list_;
				std::vector<std::shared_ptr<AgentInfo>> agents_;

				//无锁
				void checkAgent();
		};
	} //namespace xboard
} //namespace xbrother
