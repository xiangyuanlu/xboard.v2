#pragma once
#include <command.h>

#include <map>
#include <string>
#include <vector>

#include "board.h"
#include "iec61850model.h"

class Board;

enum ValueType : unsigned int {
  unKnownType = 0,
  boolType = 1,
  intType = 2,
  int64Type = 3,
  floatType = 4,
  float64Type = 5,
  stringType = 6,
  vstringType = 7,
  bstringType = 8
};

class iec61850ReadSpot : public Spot {
 public:
  double rate;            // 变比
  int mode;               //转换函数模式
  std::string transformFunc;  //转换函数
  ValueType valueType;    //值类型
  std::string ref;
  std::vector<std::string> valueIndex;  //值在数据对象中的索引,解析层次
  std::vector<std::string> timestampIndex;  //值的时间属性在报告中的解析层次
  std::vector<std::string> qualityIndex;  //值的品质属性在报告中的解析层次
  eFunctionalConstraint fc = IEC61850_FC_NONE;
  std::string rptID = "";
  std::string unit;
};

class iec61850WriteSpot : public Spot {
 public:
  ValueType valueType;  //值类型
  std::string ref;
  std::string ControlStream;  // 控制流：select、operate、cancel
  std::string controlType;    // 选控、直控,遥调
  std::string controlSpotMode;
  eFunctionalConstraint fc = IEC61850_FC_NONE;
  std::string id;
  std::string transformFunc;  //转换函数
  int mode;
};

class IEC61850Command : public Command {
 public:
  //手动构建的命令
  IEC61850Command(CommandType mode);

  std::shared_ptr<ICommand> Clone(
      std::variant<int64_t, double, std::string>& args) override;
  int DO(int sts) override;

  // 控制的参数
  std::variant<int64_t, double, std::string> val;
  std::function<bool(std::shared_ptr<IEC61850Model>& model, std::string& ref,
                     MmsValue* invalue, const std::string& id)>
      streamFunc;
};

bool Transfunc(std::shared_ptr<Board> board, iec61850ReadSpot& spotinfo, std::variant<int64_t, double, std::string>& result);

bool TransfuncWr(std::shared_ptr<Board> board, std::shared_ptr<iec61850WriteSpot> spotinfo, std::variant<int64_t, double, std::string>& result);
