// 通过解析WSDL文件创建一个报文模板，收发报文时使用该模板进行解析和组装
#pragma once
#include <string>

#include "tinyxml2.h"

namespace xbrother {
namespace xboard {

// 一级解析收包和组包，接口对象为完整的报文：string/xml_body和<Info>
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

  //使用模板解析报文，返回Info节点指针
  tinyxml2::XMLElement* GetInfo(const std::string_view& strBody,
                                tinyxml2::XMLDocument& xmlBody,
                                std::string& pk_type);
  //创建一个模板，返回Info节点指针
  tinyxml2::XMLElement* CreateInfo(tinyxml2::XMLDocument& xmlBody,
                                   const char* pk_type = "Request");
  //使用Result、ResultCause快速创建一个相应报文，用于处理器异常
  void BuildResponse(tinyxml2::XMLDocument& xmlBody, int resCode,
                     const char* resCause = "NULL");

 private:
  BSoap();
  tinyxml2::XMLDocument m_template;
};
}  // namespace xboard
}  // namespace xbrother
