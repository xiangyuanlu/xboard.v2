
#include "calc_engine.h"

#include "expr_engine.h"
#include "lua_engine.h"
namespace drivers::foundation::cal {

std::shared_ptr<CalcEngine> CreateEngine(const std::string& mode) {
  std::shared_ptr<CalcEngine> engine;

  if (mode == "lua") {
    engine = std::make_shared<LuaEngine>();
  } else {
    engine = std::make_shared<ExprEngine>();
  }
  return engine;
}

}  // namespace drivers::foundation::cal