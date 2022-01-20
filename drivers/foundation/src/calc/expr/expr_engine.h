#include <calc_engine.h>

#include <memory>
#include <mutex>
#include <set>
#include <unordered_map>
#include <vector>

struct te_expr;
struct te_variable;
namespace drivers::foundation::cal {

class ExprEngine : public CalcEngine {
  public:
  ExprEngine();
  ~ExprEngine();

  public:
  int AddExpression(const std::string& func) override;
  int Compile() override;
  std::tuple<double, int> Compute(const std::string& expr, std::function<double(int)> vals) override;

  private:
  std::mutex mtxExpr;
  te_variable* symArray = nullptr;
  int symLen = 0;
  std::vector<std::string> varArray;
  std::unique_ptr<double[]> valArray = nullptr;
  std::set<int> idSet;
  std::unordered_map<std::string, std::shared_ptr<te_expr>> exprsMap;
};

}  // namespace drivers::foundation::cal