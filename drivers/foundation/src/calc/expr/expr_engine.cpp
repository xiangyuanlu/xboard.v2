
#include <expr_engine.h>

#include "tinyexpr.h"

namespace drivers::foundation::cal {

ExprEngine::ExprEngine() {}
ExprEngine::~ExprEngine() { delete[] symArray; }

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

  if (idSet.size() > 0) {
    valArray = std::make_unique<double[]>(idSet.size());
  }

  for (auto&& id : idSet) {
    if (id == 0) {
      varArray.push_back("x");
    } else {
      varArray.push_back("y" + std::to_string(id));
    }
  }
  int index = 0;

  if (symArray != nullptr) {
    delete[] symArray;
  }
  symLen = varArray.size();
  symArray = new te_variable[symLen];

  for (auto&& var : varArray) {
    auto symbol = (symArray + index);
    symArray->name = var.c_str();
    symArray->address = &valArray[index];

    index++;
  }

  int err;
  for (auto& itm : exprsMap) {
    te_expr* expr = te_compile(itm.first.c_str(), symArray, symLen, &err);
    if (err == 0) {
      itm.second = std::shared_ptr<te_expr>(expr, [](te_expr* expr) { te_free(expr); });
    }
  }

  return 0;
}

std::tuple<double, int> ExprEngine::Compute(const std::string& exprTxt, std::function<double(int)> func) {
  std::lock_guard<std::mutex> lk(mtxExpr);
  try {
    if (exprsMap.count(exprTxt)) {
      auto expr = exprsMap.at(exprTxt);
      if (expr == nullptr) return {0, -1};

      for (auto id : idSet) {
        valArray[id] = func(id);
      }
      return {te_eval(expr.get()), 0};
    }
  } catch (...) {
  }

  return {0, -2};
}

}  // namespace drivers::foundation::cal