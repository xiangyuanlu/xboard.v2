#include "boarddef/agent.h"
#include "boarddef/platform.h"
#include <dlfcn.h>
#include <iostream>
#include <unistd.h>

using namespace std;

class MyPlatform : public IPlatform
{
public:
    bool PushValue(const std::vector<SpotValue> &values) { return true; };
    bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) { return true; };
};

typedef int (*AGENT_INITDRV_FUNC)(IPlatform *pl);

typedef int (*AGENT_FREEDRV_FUNC)();

typedef int (*AGENT_ADDBOARD_FUNC)(const BoardInfo &boardInfo);

int main()
{
    auto handle_ = dlopen("./libmodbus_agent.so", RTLD_LAZY);
    if (!handle_)
    {
        cout << "load so error" << dlerror() << endl;
        return 0;
    }

    auto init_handle_ = (AGENT_INITDRV_FUNC)dlsym(handle_, "InitDrv");
    if (!init_handle_)
    {
        cout << "get InitDrv error" << endl;
        return false;
    }
    MyPlatform mpl;
    init_handle_(&mpl);

    auto addBoard_func = (AGENT_ADDBOARD_FUNC)dlsym(handle_, "AddBoard");
    if (!addBoard_func)
    {
        cout << "get AddBoard error" << endl;
        return false;
    }
    cout << "AddBoard start" << endl;
    BoardInfo info;
    info.resource_id = "0_1";
    info.name = "test_dev";
    info.board_type = "2_5_14_1_1_1_2";
    info.is_template_board = true;
    info.limit_interval = 1000;
    info.driver = "";
    info.protocol = "modbusRTU";
    info.protocol_param = "protocol=modbusRTU;addr=1";
    info.transfer_param = "transfer=TcpTransfer;ip=192.168.4.7;port=21001;timeout=5000";
    info.rule = IRTCommandError;
    info.interrupt_rule_param = "status_rule=1;param=5";

    // string templateDir_ = "/xbrother/app/xtemplate/drivers/";
    string templateDir_ = "/home/xbrother/Development/testDD/";
    string filePath = templateDir_ + info.board_type + ".xlsx";

    if (access(filePath.c_str(), F_OK) != 0)
    {
        cout << "error" << endl;
    }

    addBoard_func(info);

    return 0;
}
