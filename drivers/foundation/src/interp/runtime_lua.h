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
  std::tuple<int, std::string> Call(const std::string &name, const std::string &arg);

  void SetTransfer(ITransfer *transfer);

 private:
  sol::state lua;

  ITransfer *transfer_ = nullptr;

 private:
  std::tuple<int, std::string> Read();
  int Write(std::string bufer);
  std::string Check(std::string name, std::string buffer);
};