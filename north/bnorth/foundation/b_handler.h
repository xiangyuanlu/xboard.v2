#pragma once

#include <functional>
#include <unordered_map>

#include "tinyxml2.h"

namespace xbrother {
namespace xboard {

//收包处理函数，参数：收包和回包的Info节点指针
using handleFunc =
    std::function<void(tinyxml2::XMLElement *, tinyxml2::XMLElement *)>;

class BHandler {
 public:
  virtual ~BHandler();
  //各自运营商添加handler
  virtual bool Init();

  virtual void Process(const std::string_view &req, std::string &res);

 protected:
  // Pk_Type-收包处理函数
  std::unordered_map<std::string, handleFunc> m_type2func;
  //一般用于处理函数缺失的错误函数，设置错误码和原因
  std::function<void(tinyxml2::XMLElement *)> m_defaultErrorFunc;
};

}  // namespace xboard
}  // namespace xbrother