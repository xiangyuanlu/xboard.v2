#include "boarddef/agent.h"
#include "boarddef/platform.h"
#include <dlfcn.h>
#include <iostream>

using namespace std;

class MyPlatform : public IPlatform
{
public:
    bool PushValue(const std::vector<SpotValue> &values) { return true; };
    bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) { return true; };
};

typedef int (*AGENT_INITDRV_FUNC)(IPlatform *pl);

typedef int (*AGENT_FREEDRV_FUNC)();

typedef int (*AGENT_ADDBOARD_FUNC)(BoardInfo &boardInfo);

int main()
{
    auto handle_ = dlopen("libmodbus.so", RTLD_LAZY);
    if (!handle_)
    {
        cout << "load so error" << endl;
        return 0;
    }

    auto init_handle_ = (AGENT_INITDRV_FUNC)dlsym(handle_, "InitDrv");
    if (!init_handle_)
    {
        return false;
    }

    auto addBoard_func = (AGENT_ADDBOARD_FUNC)dlsym(handle_, "AddBoard");
    if (!addBoard_func)
    {
        return false;
    }
    BoardInfo info;
    addBoard_func(info);

    return 0;
}