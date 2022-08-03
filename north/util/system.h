#pragma once
/*shell.h
 * description: 用于系统命令的交互，执行系统命令，获取系统结果
 * * */
#include <string>
using namespace std;
class System {
  public:
  static string GetMachineType();
  static void SetSystemFile();
  //查询设备设备mount挂载点的剩余空间，单位为sUint，支持K、M和G，默认K
  static float AvailableStorage(const string &mount, const string &unit = "K");
};
