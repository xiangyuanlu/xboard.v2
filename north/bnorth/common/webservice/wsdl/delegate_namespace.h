#pragma once

#include <string>

namespace xbrother {
namespace xboard {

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

  std::string FullName(const char* str) const;
  std::string PartName(const char* str) const;

 private:
  std::string m_namespace;  //带冒号的，例如xmlns:
};

}  // namespace xboard
}  // namespace xbrother