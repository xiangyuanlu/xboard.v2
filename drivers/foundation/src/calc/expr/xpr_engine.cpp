

#include <tinyexpr.h>
#include <xpr_engine.h>

namespace drivers::foundation::cal {

ExprEngine::ExprEngine() {}
ExprEngine::~ExprEngine() {}

int ExprEngine::AddExpression(const std::string& expr) {
  if (expr.empty()) return 1;
  if (exprsMap.count(expr)) return 1;
  exprsMap[expr] = nullptr;

  return 0;
}

int ExprEngine::Compile() {
  idSet.clear();
  idSet.insert(0);
  for (const auto& itm : exprsMap) {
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

  if (idSet.size() > 128) {
  }

  for (auto&& id : idSet) {
    if (id == 0) {
      varArray.push_back("x");
    } else {
      varArray.push_back("y" + std::to_string(id));
    }
  }
  int index = 0;
  valArray.resize(varArray.size());
  for (auto&& var : varArray) {
    symArray.push_back({var.c_str(), &valArray[index]});
    index++;
  }

  int err;
  for (auto& itm : exprsMap) {
    te_expr* expr = te_compile(itm.first.c_str(), &symArray[0], symArray.size(), &err);
    if (err == 0) {
      itm.second = std::shared_ptr<te_expr>(expr, [](te_expr* expr) { te_free(expr); });
    }
  }

  return 0;
}

std::tuple<double, int> ExprEngine::Compute(const std::string& exprTxt, std::function<std::variant<int64_t, double, std::string>(int)> func) {
  std::lock_guard<std::mutex> lk(mtxExpr);
  try {
    if (exprsMap.count(exprTxt)) {
      auto expr = exprsMap.at(exprTxt);
      if (expr == nullptr) return {0, -1};

      int inx = 0;
      for (auto id : idSet) {
        auto value = func(id);
        double doubleVal = 0.0;
        switch (value.index()) {
          case 0:
            doubleVal = static_cast<double>(std::get<0>(value));
            break;
          case 1:
            doubleVal = std::get<1>(value);
            break;
          case 2:
            doubleVal = 0.0;
            break;
        }
        valArray[(inx++)] = doubleVal;
      }
      auto result = te_eval(expr.get());
      return {result, 0};
    }
  } catch (...) {
  }

  return {0, -2};
}

}  // namespace drivers::foundation::cal