// 通过解析WSDL文件创建一个报文模板，收发报文时使用该模板进行解析和组装
#pragma once
#include <string>

#include "tinyxml2.h"

namespace xbrother {
namespace xboard {

// 工厂类，一级解析收包和组包
class BSoap {
 public:
  static BSoap& GetInstance() {
    static BSoap instance;
    return instance;
  }
  BSoap(const BSoap&) = delete;
  BSoap& operator=(const BSoap&) = delete;
  ~BSoap();

 public:
  bool CreateTemplate(const std::string& wsdlPath);

  tinyxml2::XMLNode* Unpack(const std::string_view& msg,
                            tinyxml2::XMLDocument& xmlDoc);
  bool pack(tinyxml2::XMLDocument& xmlDoc, tinyxml2::XMLNode* body);

 private:
  BSoap();
  tinyxml2::XMLDocument m_template;
};
}  // namespace xboard
}  // namespace xbrother
