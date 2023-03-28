#pragma once

#include <cinatra.hpp>
#include <functional>
#include <unordered_map>

#include "b_soap.h"

namespace xbrother {
namespace xboard {

struct hash_pair {
  template <class T1, class T2>
  size_t operator()(const std::pair<T1, T2> &p) const {
    auto hash1 = std::hash<T1>{}(p.first);
    auto hash2 = std::hash<T2>{}(p.second);
    return hash1 ^ hash2;
  }
};

//收包处理函数，参数：收包和回包的Info节点指针
using handleFunc =
    std::function<void(tinyxml2::XMLElement *, tinyxml2::XMLElement *)>;

//<Pk_Type,Code>-收包处理函数
using DelegatePkType2Func =
    std::unordered_map<std::pair<std::string, int>, handleFunc, hash_pair>;

class BHandler {
 public:
  BHandler();
  ~BHandler();
  //各自运营商添加handler
  virtual bool Init();

  void Process(const cinatra::request &req, cinatra::response &res);

 protected:
  //<Pk_Type,Code>-收包处理函数，若没有Code字段则为0
  DelegatePkType2Func m_type2func;
  //一般用于处理函数缺失的错误函数，设置错误码和原因
  std::function<void(tinyxml2::XMLElement *)> m_defaultErrorFunc;
};

}  // namespace xboard
}  // namespace xbrother