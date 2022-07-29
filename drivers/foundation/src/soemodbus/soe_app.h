#pragma once

#include <base/transfer.h>

#include <mutex>
#include <queue>

#include "command.h"
#include "interp/runtime_lua.h"

using xbrother::transfer::ITransfer;

class SoeAppImpl {
  private:
  SoeAppImpl() : isInited(false){};
  SoeAppImpl(const SoeAppImpl&) = delete;
  SoeAppImpl& operator=(const SoeAppImpl&) = delete;

  public:
  static SoeAppImpl& GetInstance() {
    static thread_local SoeAppImpl ins;
    return ins;
  }

  void ProcessSoe(std::shared_ptr<ICommand> pcmd);
  bool SetLuaFile(const std::string& file);
  bool SetTransfer(ITransfer& transfer);
  bool IsInited();

  private:
  std::string luaFile;
  RuntimeLua runtime;
  bool isInited;
};

// class SoeAppImpl {
//   private:
//   SoeAppImpl(){};
//   // SoeAppImpl(const SoeAppImpl&) = delete;
//   // SoeAppImpl& operator=(const SoeAppImpl&) = delete;

//   public:
//   static SoeAppImpl& GetInstance() {
//     static SoeAppImpl instance;
//     return instance;
//   }
//   void ProcessSoe(ICommand& cmd, ITransfer& transfer);
// };