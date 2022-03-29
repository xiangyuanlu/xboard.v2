#include "runtime_lua.h"

#include <tuple>

#include "check.h"

RuntimeLua::RuntimeLua() {}
RuntimeLua::~RuntimeLua() {}
int RuntimeLua::LoadFile(std::string file) {
  lua.open_libraries(sol::lib::base, sol::lib::string);

  lua.set_function("Xread", [&]() -> std::tuple<int, std::string> { return this->Read(); });
  lua.set_function("Xwrite", [&](std::string buffer) -> int { return this->Write(buffer); });
  lua.set_function("Xcheck",
                   [&](std::string name, std::string buffer) -> std::string { return this->Check(name, buffer); });

  auto resl = lua.script_file(file);
  if (!resl.valid()) {
    return -1;
  }
  return 0;
}

void RuntimeLua::SetTransfer(ITransfer *transfer) { transfer_ = transfer; }

int RuntimeLua::LoadParam(std::map<std::string, std::string> &params) {
  lua.set("Xparam", params);

  return 0;
}

std::tuple<int, std::string> RuntimeLua::Call(const std::string &name, const std::string &arg) {
  sol::function luaFunc = lua[name];

  return luaFunc(arg);
}

std::tuple<int, std::string> RuntimeLua::Read() {
  char buffer[512];
  int size = -1;
  if (transfer_ != nullptr) {
    size = transfer_->Recv(buffer, 512, -1);
  }
  if (size > 0) {
    return {size, std::string(buffer, size)};
  }

  return {size, ""};
}
int RuntimeLua::Write(std::string buffer) {
  if (transfer_ != nullptr) {
    return transfer_->Send(buffer.data(), buffer.size());
  }
  return -1;
}

std::string RuntimeLua::Check(std::string name, std::string buffer) {
  auto fCheck = drivers::check::CheckManager::GetInstance().GetCheckFunc(name);
  if (fCheck == nullptr) return "";
  std::vector<uint8_t> cVal;
  fCheck((uint8_t *)(buffer.data()), buffer.size(), true, cVal);

  return std::string((char *)(cVal.data()), cVal.size());
}