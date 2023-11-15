#include <calc_engine.h>

#include <memory>
#include <mutex>
#include <set>
#include <unordered_map>
#include <vector>

struct te_expr;

#ifndef TINYEXPR_H
typedef struct te_variable {
  const char* name;
  const void* address;
  int type;
  void* context;
} te_variable;

#endif

namespace drivers::foundation::cal {

class ExprEngine : public CalcEngine {
  public:
  ExprEngine();
  ~ExprEngine();

  public:
  int AddExpression(const std::string& func) override;
  int Compile() override;
  std::tuple<double, int> Compute(const std::string& expr, std::function<std::variant<int64_t, double, std::string>(int)> vals) override;

 private:
  std::mutex mtxExpr;
  std::vector<te_variable> symArray;
  int symLen = 0;
  std::vector<std::string> varArray;
  std::vector<double> valArray;

  std::set<int> idSet;
  std::unordered_map<std::string, std::shared_ptr<te_expr>> exprsMap;
};

}  // namespace drivers::foundation::cal