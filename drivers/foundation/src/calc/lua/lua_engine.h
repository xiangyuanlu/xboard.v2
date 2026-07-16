
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <sol/sol.hpp>
#include <string>
#include <unordered_map>

#include "calc_engine.h"

namespace drivers::foundation::cal {

class LuaEngine : public CalcEngine {
  public:
  LuaEngine();
  ~LuaEngine();
  int AddExpression(const std::string& func) override;
  int Compile() override;
  std::tuple<double, int> Compute(const std::string& expr, std::function<std::variant<int64_t, double, std::string>(int)> vals) override;
  std::tuple<std::variant<int64_t, double,std::string>, int> ComputeLUA(const std::string& expr, std::function<std::variant<int64_t, double, std::string>(int)> vals);
 private:
  std::mutex mtxLua;
  sol::state lua;
  std::unordered_map<std::string, sol::load_result> funcMap;

  std::set<int> idSet;
};

}  // namespace drivers::foundation::cal
