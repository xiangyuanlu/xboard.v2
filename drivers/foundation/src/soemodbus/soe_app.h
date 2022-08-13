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

  uint64_t GetLastSoeTime(std::string board_id);
  void SetLastSoeTime(std::string board_id,uint64_t t);
  private:
  std::string luaFile;
  RuntimeLua runtime;
  bool isInited;
  std::mutex soe_t_mutex;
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