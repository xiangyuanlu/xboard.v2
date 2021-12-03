#pragma once
#include "../agent.h"

using namespace xbrother::publisher;

namespace xbrother
{
    namespace modbus
    {
        class ModbusRtuAgent : public IAgent
        {
        public:
            ModbusRtuAgent();

            ~ModbusRtuAgent();

            bool Start() override;

            bool Stop() override;

            void Update(const std::string &resourceID) override;

            void Delete(const std::string &resourceID) override;

            int Control(const std::string &board_resourceID, const string &spot_resourceID, const string &value) override;

            int GetSpots(const string &board_resourceID, list<shared_ptr<ISpotInfo>> &read_spots, list<shared_ptr<ISpotInfo>> &write_spots) override;

            int Debug(const string &board_resourceID, const string &debug_id, std::vector<shared_ptr<CommandLogInfo>> &logs) override;

            int Test(const string &board_resourceID, list<shared_ptr<BoardTestResult>> &res) override;

            int ChangeCollectStatus(const string &board_resourceID, bool is_collect) override;

            int GetStatus(const string &board_resourceID, shared_ptr<BoardStatus> &info) override;

            int PrivateOperate(const string &board_resourceID, bool is_extend, const string &operate_func, const string &params, string &res) override;

        protected:
            void Collect();
        };

#ifdef __cplusplus
        extern "C"
        {
#endif

            IAgent *CreateAgent();

            string GetVer();

#ifdef __cplusplus
        }
#endif
    } //namespace modbus
} // namespace xbrother
