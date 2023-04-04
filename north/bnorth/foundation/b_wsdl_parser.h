//从wsdl文件解析出soap消息模板
#pragma once;
#include <string>
#include <unordered_map>

#include "tinyxml2.h"

namespace xbrother {
namespace xboard {
class BWSDLparser {
 public:
  bool CreateTemplate(tinyxml2::XMLDocument& wsdlDoc,
                      tinyxml2::XMLDocument& reqTemp,
                      tinyxml2::XMLDocument& respTemp);

 private:
  //用于设置节点的命名空间
  class DelegateNamespace {
   public:
    DelegateNamespace() = default;
    DelegateNamespace(const char* str);
    DelegateNamespace(const string& str);

    void SetNamespace(const char* str);
    void SetNamespace(const string& str);
    bool LoadNsFromStr(const char* str);

    inline const std::string& GetNameSpace() { return m_namespace; }

    std::string FullName(const char* str);
    std::string PartName(const char* str);

   private:
    std::string m_namespace;  //带冒号的，例如xmlns:
  };
};

namespace wsdlUtil {
std::string GetAbbrNameBySuffix(const char* str, const std::string& suffix);
}

}  // namespace xboard
}  // namespace xbrother