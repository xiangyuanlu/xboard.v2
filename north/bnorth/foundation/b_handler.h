#pragma once

#include <cinatra.hpp>
#include <functional>
#include <unordered_map>

#include "b_soap.h"

namespace xbrother {
namespace xboard {

//收包处理函数，参数：收包和回包的Info节点指针
using handleFunc =
    std::function<void(tinyxml2::XMLElement *, tinyxml2::XMLElement *)>;

class BHandler {
 public:
  BHandler();
  ~BHandler();
  //各自运营商添加handler
  virtual bool Init();

  void Process(const cinatra::request &req, cinatra::response &res);

 protected:
  // Pk_Type-收包处理函数
  std::unordered_map<std::string, handleFunc> m_type2func;
};

}  // namespace xboard
}  // namespace xbrother