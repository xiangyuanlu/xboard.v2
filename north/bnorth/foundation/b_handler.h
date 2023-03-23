#pragma once

#include <cinatra.hpp>
#include <functional>
#include <unordered_map>

#include "b_soap.h"

namespace xbrother {
namespace xboard {

//收包处理函数，参数：收包和回包的Info节点指针
using recvFunc =
    std::function<void(tinyxml2::XMLElement *, tinyxml2::XMLElement *)>;
//发包处理函数，参数：http客户端
using sendFunc =
    std::function<void(const std::shared_ptr<cinatra::http_client> &)>;

class BRecHandler {
 public:
  BRecHandler();
  ~BRecHandler();
  //各自运营商添加handler
  bool LoadHandler();

  void Receive(const cinatra::request &req, cinatra::response &res);

 private:
  // Pk_Type-收包处理函数
  std::unordered_map<std::string, recvFunc> m_type2func;
};

class BSendHandler {
 private:
  /* data */
 public:
  BSendHandler(/* args */);
  ~BSendHandler();
  void Send();

 private:
  // Pk_Type-发包处理函数
  std::unordered_map<std::string, sendFunc> m_type2func;
};

void handle();

}  // namespace xboard
}  // namespace xbrother