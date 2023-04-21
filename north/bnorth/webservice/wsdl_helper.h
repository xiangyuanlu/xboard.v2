//从wsdl文件解析出soap消息模板
/*
通常的wsdl可能有多个portType，这将会解出多个报文模板，但B接口只有一个
为方便起见，视为一个wsdl文件只含一个portype，解出一个input和一个output
*/
#pragma once
#include <string>

#include "third_party/xpack/thirdparty/rapidxml/rapidxml.hpp"

namespace xbrother {
namespace xboard {
class WSDLhelper {
 public:
  WSDLhelper() = default;
  WSDLhelper(const std::string& wsdlPath);

  bool Parse(const std::string& strContent);

  bool ParseFile(const std::string& wsdlPath);

 private:
  //用于设置节点的命名空间
  class DelegateNamespace {
   public:
    DelegateNamespace() = default;
    DelegateNamespace(const char* str);
    DelegateNamespace(const std::string& str);

    static bool ScanNamespace(const char* str, std::string& result);

    void SetNamespace(const char* str);
    void SetNamespace(const std::string& str);
    bool LoadNsFromStr(const char* str);

    inline const std::string& GetNameSpace() { return m_namespace; }

    std::string FullName(const char* str);
    std::string PartName(const char* str);

   private:
    std::string m_namespace;  //带冒号的，例如xmlns:
  };
  //全局wsdl节点命名空间
  DelegateNamespace wsdlNs;
  // xml属性名命名空间
  DelegateNamespace xmlNs;
  //业务命名空间
  DelegateNamespace businessNs;

  rapidxml::xml_document<> m_doc;
};

namespace wsdlUtil {
std::string GetAbbrNameBySuffix(const char* str, const std::string& suffix);
}

}  // namespace xboard
}  // namespace xbrother