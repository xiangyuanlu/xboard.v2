//
// Created by zhangyongchang on 2019/6/14.
//

#ifndef XBROTHER_I_AGENT_H
#define XBROTHER_I_AGENT_H

#include <string>
#include <vector>

#include "pkg/publisher/publisher.h"
#include "lib/types/command_logger.h"

namespace xbrother {
	class IAgent {
		public:
			IAgent() {};

			virtual ~IAgent() {};

			virtual bool Start() = 0;

			virtual bool Stop() = 0;

			virtual void Update(const std::string &resourceID) = 0;

			virtual void Delete(const std::string &resourceID) = 0;

			virtual int
				Control(const std::string &board_resourceID, const std::string &spot_resourceID, const std::string &value) = 0;

			virtual int GetSpots(const std::string &board_resourceID,
					std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> &read_spots,
					std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> &write_spots) = 0;

			virtual int Debug(const std::string &board_resourceID, const std::string &debug_id,
					std::vector<std::shared_ptr<CommandLogInfo>> &logs) = 0;

			virtual int Test(const std::string &board_resourceID, std::vector<std::shared_ptr<BoardTestResult>> &res) = 0;

			virtual int ChangeCollectStatus(const std::string &board_resourceID, bool is_collect) = 0;

			virtual int GetStatus(const std::string &board_resourceID, std::shared_ptr<BoardStatus> &info) = 0;

			virtual int
				PrivateOperate(const std::string &board_resourceID, bool is_extend, const std::string &operate_func,
						const std::string &params, std::string &res) {
					return 0;
				};
	};
} // namespace xbrother

#endif
