#pragma once
#include <string>

#include "file/b_file.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {
class IBStorage {
 public:
  IBStorage() {}
  virtual ~IBStorage() {}

  //初始化
  virtual int Init(const std::string& type) = 0;
  //反初始化
  virtual int Unmarshal(const std::string& rule) = 0;
  //存储
  virtual int Storage(const SpotValue& spot) = 0;
  //检测新的一天或者是否到达时间间隔
  virtual int Check() = 0;

  //修改参数,做通用接口，根据类型区分，param可以是json
  virtual int SetParam(const std::string& type, const std::string& param) = 0;

 protected:
  std::shared_ptr<IBFile> m_file;
};
}  // namespace xboard
}  // namespace xbrother
