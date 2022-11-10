#include "runtime_lua.h"

#include <tuple>

#include "check.h"
#include "log/log.h"

RuntimeLua::RuntimeLua() {}
RuntimeLua::~RuntimeLua() { lua.stack_clear(); }
int RuntimeLua::LoadFile(std::string file) {
  lua.open_libraries(sol::lib::base, sol::lib::string, sol::lib::table,
                     sol::lib::math, sol::lib::os);

  lua.set_function(
      "Xread", [&]() -> std::tuple<int, std::string> { return this->Read(); });
  lua.set_function(
      "Xwrite", [&](std::string buffer) -> int { return this->Write(buffer); });
  lua.set_function("Xcheck",
                   [&](std::string name, std::string buffer, int start,
                       int end) -> std::string {
                     return this->Check(name, buffer, start, end);
                   });
  lua.set_function("Xlog",
                   [&](std::string buffer) -> void { Info(buffer.c_str()); });

  auto resl = lua.script_file(file);
  if (!resl.valid()) {
    return -1;
  }
  return 0;
}

void RuntimeLua::SetTransfer(ITransfer *transfer) { transfer_ = transfer; }
void RuntimeLua::SetWriteCallback(std::function<int(std::string)> func) {
  this->callbackWr_ = func;
}
int RuntimeLua::LoadParam(std::map<std::string, std::string> &params) {
  lua.set("Xparam", params);
  return 0;
}

void RuntimeLua::Call(const std::string &name, const std::string &arg) {
  sol::function luaFunc = lua[name];

  luaFunc(arg);
}

sol::optional<sol::table> RuntimeLua::Result() { return lua["Xret"]; }

// std::tuple<int, std::string> RuntimeLua::Read() {
//   char buffer[2 * 1024];
//   int size = 0;
//   if (transfer_ != nullptr) {
//     for (;;) {
//       int len = transfer_->Recv(buffer, 2 * 1024, size <= 0 ? -1 : 50);
//       if (len <= 0) break;
//       size += len;
//     }
//   } else {
//     size = -1;
//   }
//   if (size > 0) {
//     return {size, std::string(buffer, size)};
//   }

//   return {size, ""};
// }
std::tuple<int, std::string> RuntimeLua::Read() {
  std::vector<char> res_buffer;
  char buffer[2 * 1024];
  int size = 0;
  if (transfer_ != nullptr) {
    for (;;) {
      int newlen = transfer_->Recv(buffer, 2 * 1024, size <= 0 ? -1 : 50);
      if (newlen <= 0) break;
      //为res_buffer申请额外的newlen空间并直接复制内存
      res_buffer.resize(size + newlen);
      std::memcpy(&res_buffer[size], buffer, newlen);
      size += newlen;
    }
  } else {
    size = -1;
  }
  if (size > 0) {
    return {size, std::string(res_buffer.data(), size)};
  }

  return {size, ""};
}

int RuntimeLua::Write(std::string buffer) {
  if (transfer_ != nullptr) {
    if (callbackWr_ != nullptr) {
      callbackWr_(buffer);
    }
    return transfer_->Send(buffer.data(), buffer.size());
  }
  return -1;
}

std::string RuntimeLua::Check(std::string name, std::string buffer, int start,
                              int end) {
  auto fCheck = drivers::check::CheckManager::GetInstance().GetCheckFunc(name);
  if (fCheck == nullptr) return "";

  if (start <= 0 || start > buffer.size()) return "";
  if (end < 0) {
    end = buffer.size() + 1 + end;
  }
  if (end >= 0 && end < start) {
    end = start;
  }
  std::vector<uint8_t> cVal;
  fCheck((uint8_t *)(buffer.data()) + start - 1, end - start + 1, false, cVal);

  return std::string((char *)(cVal.data()), cVal.size());
}