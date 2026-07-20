#pragma once

#include <base/transfer.h>

#include <map>
#include <sol/sol.hpp>
#include <string>
#include <tuple>

using xbrother::transfer::ITransfer;

class RuntimeLua {
  public:
  RuntimeLua();
  ~RuntimeLua();
  int LoadFile(std::string file);
  int LoadParam(std::map<std::string, std::string> &params);
  int Call(const std::string &name, const std::string &arg);

  sol::optional<sol::table> Result();

  void SetTransfer(ITransfer *transfer);
  void SetWriteCallback(std::function<int(std::string)> func);

  private:
  std::function<int(std::string)> callbackWr_;
  std::unordered_map<std::string, sol::lib> libMap;

  sol::state lua;
  ITransfer *transfer_ = nullptr;

  private:
  std::tuple<int, std::string> Read();
  int Write(std::string bufer);
  /**
   * @brief 计算校验函数
   *
   * @param name 校验函数的名字
   * @param buffer
   * @param start ,开始字节索引，这个参数保持LUA调用的一致性，从1开始，
   * @param end ，结束的字节的索引，这个参数保持LUA调用的一致性，-1 代表倒数第一个字节
   * @return std::string
   */
  std::string Check(std::string name, std::string buffer, int start, int end);
  //带参数读
  std::tuple<int, std::string> ReadWithParam(const std::map<std::string, std::string> &param);
  // UDP主动上报读：返回 payload 和来源地址
  std::tuple<int, std::string, std::string, int> UdpRead(const std::map<std::string, std::string> &param);
  //带参数写
  int WriteWithParam(std::string &buffer, const std::map<std::string, std::string> &param);
};
