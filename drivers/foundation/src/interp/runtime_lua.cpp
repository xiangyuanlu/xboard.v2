#include "runtime_lua.h"

#include <absl/strings/str_split.h>
#include <collect_config.h>

#include <iostream>
#include <cstring>
#include <tuple>

#include "check.h"
#include "log/log.h"
RuntimeLua::RuntimeLua() {
  libMap = {{"package", sol::lib::package}, {"coroutine", sol::lib::coroutine},
            {"debug", sol::lib::debug},     {"bit32", sol::lib::bit32},
            {"io", sol::lib::io},           {"ffi", sol::lib::ffi},
            {"jit", sol::lib::jit},         {"utf8", sol::lib::utf8},
            {"count", sol::lib::count}};
}
RuntimeLua::~RuntimeLua() { lua.stack_clear(); }
int RuntimeLua::LoadFile(std::string file) {
  lua.open_libraries(sol::lib::base, sol::lib::string, sol::lib::table,
                     sol::lib::math, sol::lib::os);
  for (const auto &lib : libMap) {
    lua.open_libraries(lib.second);
  }

  lua.set_function(
      "Xread", [&]() -> std::tuple<int, std::string> { return this->Read(); });
  lua.set_function(
      "Xwrite", [&](std::string buffer) -> int { return this->Write(buffer); });
  lua.set_function("Xcheck",
                   [&](std::string name, std::string buffer, int start,
                       int end) -> std::string {
                     return this->Check(name, buffer, start, end);
                   });
  lua.set_function("Xlog", [&](std::string buffer) -> void {
    OpDebug("lua debug log:{}", buffer);
  });
  lua.set("Xparam", std::map<std::string, std::string>());
  lua.set_function("XreadWithParam",
                   [&](std::map<std::string, std::string> param)
                       -> std::tuple<int, std::string> {
                     return this->ReadWithParam(param);
                   });
  lua.set_function("XudpRead",
                   [&](std::map<std::string, std::string> param)
                       -> std::tuple<int, std::string, std::string, int> {
                     return this->UdpRead(param);
                   });
  lua.set_function(
      "XwriteWithParam",
      [&](std::string buffer, std::map<std::string, std::string> param) -> int {
        return this->WriteWithParam(buffer, param);
      });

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
  //使用直接赋值而不是lua.set("Xparam", params)，不会产生垃圾、造成内存碎片
  for (const auto &param : params) {
    lua["Xparam"][param.first] = param.second;
  }
  return 0;
}

int RuntimeLua::Call(const std::string &name, const std::string &arg) {
  sol::protected_function luaFunc(lua[name]);
  // sol::function luaFunc = lua[name];
  sol::protected_function_result res = luaFunc(arg);
  if (!res.valid()) {
    sol::error err = res;
    Error("lua error:{}", err.what());
    return -1;
  }
  return 0;
}

sol::optional<sol::table> RuntimeLua::Result() { return lua["Xret"]; }

std::tuple<int, std::string> RuntimeLua::Read() {
  std::vector<char> res_buffer;
  char buffer[2 * 1024];
  int size = 0;

  if (transfer_ != nullptr) {
    for (;;) {
      int newlen = transfer_->Recv(buffer, 2 * 1024, size <= 0 ? -1 : 200);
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
    transfer_->Flush();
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

std::tuple<int, std::string> RuntimeLua::ReadWithParam(
    const std::map<std::string, std::string> &param) {
  std::vector<uint8_t> res_buffer;
  std::vector<uint8_t> buffer;
  int size = 0;

  if (transfer_ != nullptr) {
    transfer_->Flush();
    for (;;) {
      int newlen =
          transfer_->RecvWithParam(buffer, param, size <= 0 ? -1 : 200);
      if (newlen <= 0) break;
      //为res_buffer申请额外的newlen空间并直接复制内存
      res_buffer.resize(size + newlen);
      std::memcpy(&res_buffer[size], buffer.data(), newlen);
      size += newlen;
    }
  } else {
    size = -1;
  }
  if (size > 0) {
    return {size, std::string((char *)res_buffer.data(), size)};
  }

  return {size, ""};
}

std::tuple<int, std::string, std::string, int> RuntimeLua::UdpRead(
    const std::map<std::string, std::string> &param) {
  if (transfer_ == nullptr) {
    return {-1, "", "", 0};
  }

  std::map<std::string, std::string> read_param = param;
  read_param["with_source"] = "1";

  std::vector<uint8_t> buffer;
  int size = transfer_->RecvWithParam(buffer, read_param, -1);
  if (size <= 0) {
    return {size, "", "", 0};
  }

  if (size < 6) {
    return {size, std::string(reinterpret_cast<char *>(buffer.data()), size), "", 0};
  }

  uint8_t *raw = buffer.data();
  std::string source_ip = std::to_string(raw[0]) + "." +
                          std::to_string(raw[1]) + "." +
                          std::to_string(raw[2]) + "." +
                          std::to_string(raw[3]);
  int source_port = (static_cast<int>(raw[4]) << 8) | static_cast<int>(raw[5]);

  return {size - 6,
          std::string(reinterpret_cast<char *>(buffer.data() + 6), size - 6),
          source_ip, source_port};
}

int RuntimeLua::WriteWithParam(
    std::string &buffer, const std::map<std::string, std::string> &param) {
  if (transfer_ != nullptr) {
    if (callbackWr_ != nullptr) {
      callbackWr_(buffer);
    }
    transfer_->Flush();
    std::vector<uint8_t> buf = std::vector<uint8_t>(
        (uint8_t *)buffer.data(), (uint8_t *)buffer.data() + buffer.size());
    return transfer_->SendWithParam(buf, param);
  }
  return -1;
}
