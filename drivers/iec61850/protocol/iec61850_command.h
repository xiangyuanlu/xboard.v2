#pragma once
#include <command.h>

#include <map>
#include <string>
#include <vector>

#include "board.h"
#include "iec61850model.h"

class Board;

class iec61850ReadSpot : public Spot {
 public:
  double rate;            // 变比
  std::string valueType;  //值类型
  std::string ref;
  std::vector<std::string> valueIndex;  //值在数据对象中的索引,解析层次
  std::vector<std::string> timestampIndex;  //值的时间属性在报告中的解析层次
  std::vector<std::string> qualityIndex;  //值的品质属性在报告中的解析层次
  std::string fc_str = "";
};

class iec61850WriteSpot : public Spot {
 public:
  std::string valueType;  //值类型
  std::string ref;
  std::string ControlStream;  // 控制流：select、operate、cancel
  std::string controlType;    // 选控、直控,遥调
  std::string controlSpotMode;
  std::string fc_str = "";
};

class IEC61850Command : public Command {
 public:
  //手动构建的命令
  IEC61850Command(CommandType mode);

  std::shared_ptr<ICommand> Clone(
      std::variant<int64_t, double, std::string>& args) override;
  int DO(int sts) override;

  // 以下两个map都是读测点的部分
  // 是否要加锁，看后续情况
  // report -> Iec61850 spot
  std::unordered_map<std::string,
                     std::vector<std::shared_ptr<iec61850ReadSpot>>>
      reportMap_;
  // resourceid -> Iec61850 spot
  std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>>
      spotinfoMap_;
  // 控制的参数
  std::variant<int64_t, double, std::string> val;
  std::function<bool(std::shared_ptr<iec61850model>& model, std::string& ref,
                     MmsValue* invalue)>
      streamFunc;
};
