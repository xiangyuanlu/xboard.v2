#pragma once
// #include <board.h>

#include <functional>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "codec_manager.h"
// 包含测点解码（解析函数）、变比、转换处理
class Board;
class ISpotParser {
 public:
  ISpotParser(){};

  virtual ~ISpotParser(){};

  virtual bool Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) = 0;

  virtual bool ParseWithDebug(const unsigned char *data, size_t t,
                              std::variant<int64_t, double, std::string> &result) = 0;
};

class BinarySpotParser : public ISpotParser {
 public:
  BinarySpotParser();
  BinarySpotParser(std::shared_ptr<Board> brd, std::string &parseParam, int mode, const std::string &converterParam,
                   double coefficient, int bitOffset, int bitSize, bool decodeMode = true);

  ~BinarySpotParser();

  //返回值 variant，由spot判断里面值类型后再取用
  bool Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) override;

  bool ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) override;

  int RecaculateParam(int bitOffset, int size);

 protected:
  double coefficient_;     //系数
  int convert_mode_ = -1;  //转换函数的模式 -1:转换函数为空, 0:四则运算  1：Lua表达式
  std::string converter_param_;
  drivers::codec::EncodeFunc encode_;
  drivers::codec::DecodeFunc decode_;

  drivers::codec::CodecParam codecparam;  //约定传偏移好的数据，还是原始数据

 private:
  bool Transfunc(std::variant<int64_t, double, std::string> &result);
  std::weak_ptr<Board> brd_;
};