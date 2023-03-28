// 通过解析WSDL文件创建一个报文模板，收发报文时使用该模板进行解析和组装
// 原则上包括SC、FSU收发应该有四个模板，第三方为省事做成了一个，只需要解析一个模板即可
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
  bool LoadTemplate();

  tinyxml2::XMLElement* GetInfo(const std::string_view& strBody,
                                tinyxml2::XMLDocument& xmlBody,
                                std::pair<string, int>& pk_type);

  tinyxml2::XMLElement* CreateInfo(tinyxml2::XMLDocument& xmlBody,
                                   const std::pair<string, int>& pkType,
                                   const std::string& msg_type = "Request");

 private:
  BSoap() = default;
  struct SoapTemplate {
    tinyxml2::XMLDocument xmlBody;  //模板body
    int dataIndex;                  //数据节点层级,单节点时为1
    std::string dataName;           //数据节点名称
  };
  SoapTemplate m_template;
  std::string m_templatePath;
  std::atomic<bool> m_templateAvailable;
};
}  // namespace xboard
}  // namespace xbrother
