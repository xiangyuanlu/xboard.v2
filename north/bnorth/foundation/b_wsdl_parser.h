//从wsdl文件解析出soap消息模板
#pragma once
#include <string>
#include <unordered_map>

#include "tinyxml2.h"

namespace xbrother {
namespace xboard {
class BWSDLparser {
 public:
  int CreateTemplate(tinyxml2::XMLDocument& wsdlDoc,
                     tinyxml2::XMLDocument& reqTemp,
                     tinyxml2::XMLDocument& respTemp);

 private:
  void DefineEnvelope(tinyxml2::XMLElement* envNode, std::string& sName);

  tinyxml2::XMLElement* CreateCommonBody(tinyxml2::XMLElement* envNode,
                                         const char* operationName);

  void DefineInvoke(tinyxml2::XMLElement* invokeNode,
                    tinyxml2::XMLElement* bindingOperation,
                    const char* operationName);

  tinyxml2::XMLElement* CreateDataBody(tinyxml2::XMLElement* msgElement,
                                       tinyxml2::XMLElement* invokeNode);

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
  // wsdl属性定义节点指针
  tinyxml2::XMLElement* defineElement;
};

namespace wsdlUtil {
std::string GetAbbrNameBySuffix(const char* str, const std::string& suffix);
}

}  // namespace xboard
}  // namespace xbrother