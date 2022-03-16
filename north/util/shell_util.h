#ifndef SHELL_UTIL_H
#define SHELL_UTIL_H
/*shell_util.h
 * description: 用于系统命令的交互，执行系统命令，获取系统结果
 * * */

#include <string.h>

#include <memory>
#include <string>

using namespace std;

//执行系统命令
void ExecCmdWithoutResult(const string &cmd);
bool writeSystemCmdWithResultOriginal(const string &cmd, string &result);
bool writeSystemCmdWithResultNoEndl(const string &cmd, string &result);
#endif