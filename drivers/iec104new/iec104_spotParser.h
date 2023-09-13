#pragma once;
#include "spot_parse.h"

class Iec104spotParser : public ISpotParser {
 public:
  Iec104spotParser();
  // mode:转换函数模式，converterParam:转换函数，coefficient:变比
  Iec104spotParser(std::shared_ptr<Board> brd, int mode, const std::string &converterParam, double coefficient);

  ~Iec104spotParser();

  //返回值 variant，由spot判断里面值类型后再取用
  bool Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) override;

  bool ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) override;

 protected:
  double coefficient_;     //变比系数
  int convert_mode_ = -1;  //转换函数的模式 -1:转换函数为空, 0:四则运算  1：Lua表达式
  std::string converter_param_;

 private:
  bool Transfunc(std::variant<int64_t, double, std::string> &result);
  std::weak_ptr<Board> brd_;
};
