#include "modbus_rtu_agent.h"

namespace xbrother
{
    namespace modbus
    {
        ModbusRtuAgent::ModbusRtuAgent() : flag_(false)
        {
        }

        ModbusRtuAgent::~ModbusRtuAgent()
        {
        }

        bool ModbusRtuAgent::Start()
        {

            return true;
        }

        bool ModbusRtuAgent::Stop()
        {
            return true;
        }

        void ModbusRtuAgent::Update(const string &resourceID)
        {
            /*             增改 agent接口：UpdateBoard， 参数：res_id
 实现步骤：
 1.调用http获取设备信息（数据库接口模块，当前先写死），输入参数：id 返回参数：boardInfo
 加载Excel生成board、spot、command等，生成bus，启动采集
 board中包含 protocol：组包收包方式，command：包含code 组包所需参数  
 bus（线程）  transfer（只管数据传输）  内部存储board弱指针，线程执行board的采集任务
 list<transfer, list<board>>
 agent:thread? 一个transfer一个线程，*/
        }

        void ModbusRtuAgent::Delete(const string &resourceID)
        {
        }

        int ModbusRtuAgent::Control(const string &board_resourceID, const string &spot_resourceID, const string &value)
        {
            return board->Control(spot_resourceID, value);
        }

        int ModbusRtuAgent::GetSpots(const string &board_resourceID, list<shared_ptr<ISpotInfo>> &read_spots, list<shared_ptr<ISpotInfo>> &write_spots)
        {
            return SUCCESS_X;
        }

        int ModbusRtuAgent::Debug(const string &board_resourceID, const string &debug_id, std::vector<shared_ptr<CommandLogInfo>> &logs)
        {

            return board->Debug(debug_id, logs);
        }

        int ModbusRtuAgent::Test(const string &board_resourceID, list<shared_ptr<BoardTestResult>> &res)
        {

            return board->Test(res);
        }

        int ModbusRtuAgent::ChangeCollectStatus(const string &board_resourceID, bool is_collect)
        {

            return SUCCESS_X;
        }

        int ModbusRtuAgent::GetStatus(const string &board_resourceID, shared_ptr<BoardStatus> &info)
        {

            return SUCCESS_X;
        }

        int ModbusRtuAgent::PrivateOperate(const string &board_resourceID, bool is_extend, const string &operate_func, const string &params, string &res)
        {

            return AGENT_BOARD_ERROR;
        }

        IAgent *CreateAgent()
        {
            return new ModbusRtuAgent();
        }

        string GetVer()
        {
            return version;
        }
    } //namespace modbus
} // namespace xbrother