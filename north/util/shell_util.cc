#include "shell_util.h"

#include <fstream>
#include <iostream>

using namespace std;

bool writeSystemCmdWithResultOriginal(const string &cmd, string &result) {
  FILE *stream = NULL;
  stream = popen(cmd.c_str(), "r");  //以只读方式打开
  if (stream == NULL) {              //判断是否打开失败
    return false;
  }

  char buffer[1024];
  memset(buffer, 0, sizeof(buffer));
  while (fgets(buffer, sizeof(buffer), stream) != NULL) {  //循环读取
    result += buffer;
    memset(buffer, 0, sizeof(buffer));
  }

  pclose(stream);
  return true;
}
//输出结果去掉\n，适合于命令执行结果只有单行
bool writeSystemCmdWithResultNoEndl(const string &cmd, string &result) {
  FILE *stream = NULL;
  stream = popen(cmd.c_str(), "r");  //以只读方式打开
  if (stream == NULL) {              //判断是否打开失败
    return false;
  }

  char buffer[1024];
  memset(buffer, 0, sizeof(buffer));
  while (fgets(buffer, sizeof(buffer), stream) != NULL) {  //循环读取
    if (buffer[strlen(buffer) - 1] == '\n') {
      buffer[strlen(buffer) - 1] = '\0';
    }
    result += buffer;
    memset(buffer, 0, sizeof(buffer));
  }

  pclose(stream);
  return true;
}

void ExecCmdWithoutResult(const string &cmd) { system(cmd.c_str()); }
