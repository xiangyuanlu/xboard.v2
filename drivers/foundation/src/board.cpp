#include "board.h"

#include <absl/strings/str_replace.h>
#include <absl/strings/str_split.h>

#include <string_view>
#include <vector>

#include "calc/calc_engine.h"

/*
///funcTxt :转换函数的表达式
*/
std::pair<int, std::string> Board::AddTransFunc(const std::string& funcTxtIn) {
  if (funcTxtIn.empty()) return {-1, ""};

  std::string_view funcView = absl::StripLeadingAsciiWhitespace(funcTxtIn);
  std::string funcTxt = absl::StrReplaceAll(
      funcView, {{"（", "("}, {"）", ")"}, {"　", " "}, {"｛", "{"}, {"｝", "}"}, {"：", ":"}});  //全角替换成半角
  if (absl::StartsWithIgnoreCase(funcTxt, "lua:")) {
    if (calcLua == nullptr) {
      calcLua = drivers::foundation::cal::CreateEngine("lua");
    }

    std::vector<std::string_view> luaExpr =
        absl::StrSplit(absl::StripAsciiWhitespace(funcTxt), "lua:", absl::SkipEmpty());

    if (luaExpr.size() == 1) {
      std::string luaTxt = std::string(luaExpr[0]);
      calcLua->AddExpression(luaTxt);

      return {1, luaTxt};
    }
  } else {
    if (calcExpr == nullptr) {
      calcExpr = drivers::foundation::cal::CreateEngine("");
    }
    calcExpr->AddExpression(funcTxt);
    return {0, funcTxt};
  }

  return {-1, ""};
}

void Board::CompileFunc() {
  if (calcExpr != nullptr) {
    calcExpr->Compile();
  }
  if (calcLua != nullptr) {
    calcLua->Compile();
  }
}

double Board::GetSpotValue(int idx) {
  if (idx < 0) {
    return 0;
  }
  if (auto kv = spotByIdx_.find(idx); kv != spotByIdx_.end()) {
    int valIdx = kv->second->lastValue_.index();
    if (valIdx == 0) {
      return std::get<0>(kv->second->lastValue_);
    } else if (valIdx == 1) {
      return std::get<1>(kv->second->lastValue_);
    }
  }

  return 0;
}

int Board::Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value) {
  if (auto kv = cmdById_.find(spot_id); kv != cmdById_.end()) {
    auto valNew = value;
    auto cmdNew = kv->second->Clone(valNew);
    if (cmdNew == nullptr) {
      return -2;
    }
    std::lock_guard<std::mutex> lock(mtxWrCmd_);

    write_commands_.push_back(cmdNew);
    // TODO: ICommand加Wait
    return 0;
  }

  return -1;
}