#include "lua_engine.h"

using namespace sol;
namespace drivers::foundation::cal {

LuaEngine::LuaEngine() { lua.open_libraries(sol::lib::base, sol::lib::string, sol::lib::table, sol::lib::math, sol::lib::os); }
LuaEngine::~LuaEngine() { lua.stack_clear(); }

int LuaEngine::AddExpression(const std::string& funcTxt) {
  if (funcTxt.empty()) return -1;
  if (funcMap.count(funcTxt) > 0) return 0;

  funcMap[funcTxt] = lua.load(funcTxt);
  return 0;
}

int LuaEngine::Compile() {
  idSet.clear();
  idSet.insert(0);
  for (const auto& itm : funcMap) {
    auto expr = itm.first.c_str();
    int index = 0;
    int yIndex = -1;
    int yLen = 0;
    while (expr[index]) {
      char c = expr[index];
      if (c == 'y') {
        if (index > 0 && isalpha(expr[index - 1])) {
          yIndex = -1;
          yLen = 0;
        } else {
          yIndex = index;
          yLen = 0;
        }
      } else if (isalnum(c)) {
        if (yIndex >= 0) {
          yLen++;
        }
      } else {
        if (yLen > 0) {
          auto id = std::stoi(expr + yIndex + 1);
          idSet.insert(id);
        }
        yIndex = -1;
        yLen = 0;
      }

      index++;
    }
    if (yLen > 0) {
      auto id = std::stoi(expr + yIndex + 1);
      idSet.insert(id);
    }
  }

  return 0;
}

std::tuple<double, int> LuaEngine::Compute(const std::string& exprTxt, std::function<std::variant<int64_t, double, std::string>(int)> func) {
  std::lock_guard<std::mutex> lk(mtxLua);
  try {
    if (funcMap.count(exprTxt)) {
      auto& exprLua = funcMap.at(exprTxt);
      if (exprLua.valid()) {
        for (const auto& id : idSet) {
          if (id == 0) {
            lua["x"] = func(id);
          } else {
            lua["y" + std::to_string(id)] = func(id);
          }
        }
        
        return {exprLua(), 0};
      }
      return {0, -1};
    }
  } catch (...) {
  }

  return {0, -2};
}

std::tuple<std::variant<int64_t, double,std::string>, int> LuaEngine::ComputeLUA(const std::string& exprTxt, std::function<std::variant<int64_t, double, std::string>(int)> func) {
  std::lock_guard<std::mutex> lk(mtxLua);
  try {
    if (funcMap.count(exprTxt)) {
      auto& exprLua = funcMap.at(exprTxt);
      if (exprLua.valid()) {
        for (const auto& id : idSet) {
          if (id == 0) {
            lua["x"] = func(id);
          } else {
            lua["y" + std::to_string(id)] = func(id);
          }
        }
        // Execute the Lua expression and get result as sol::object
        sol::object result = exprLua.call<sol::object>();
        std::variant<int64_t, double, std::string> variantResult;
        // Try to convert to different types based on Lua type
        sol::type resultType = result.get_type();
        if (resultType == sol::type::number) {
          // Try int64_t first, then double
          if (result.is<int64_t>()) {
            variantResult = result.as<int64_t>();
          } else if (result.is<int>()) {
            variantResult = static_cast<int64_t>(result.as<int>());
          } else {
            variantResult = result.as<double>();
          }
        } else if (resultType == sol::type::string) {
          variantResult = result.as<std::string>();
        } else {
          // For other types, try to convert to string
          variantResult = result.as<std::string>();
        }
        return {variantResult, 0};
      }
      return {std::string(""), -1};
    }
  } catch (...) {
  }

  return {std::string(""), -2};
}

}  // namespace drivers::foundation::cal