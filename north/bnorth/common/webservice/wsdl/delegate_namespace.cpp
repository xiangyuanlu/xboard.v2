#include "delegate_namespace.h"

#include <cstring>

namespace xbrother {
namespace xboard {

using namespace std;

DelegateNamespace::DelegateNamespace(const char* str) { m_namespace = str; }

DelegateNamespace::DelegateNamespace(const string& str) { m_namespace = str; }

bool DelegateNamespace::ScanNamespace(const char* str, string& result) {
  for (size_t i = 0, n = strlen(str); i < n; ++i) {
    if (*(str + i) == ':') {
      result = string(str, i);
      return true;
    }
  }
  return false;
}

void DelegateNamespace::SetNamespace(const char* str) { m_namespace = str; }

void DelegateNamespace::SetNamespace(const string& str) { m_namespace = str; }

bool DelegateNamespace::LoadNsFromStr(const char* str) {
  for (size_t i = 0, n = strlen(str); i < n; ++i) {
    if (*(str + i) == ':') {
      m_namespace = string(str, i + 1);
      return true;
    }
  }
  return false;
}

//传入一个节点名，返回附加上命名空间的全名
string DelegateNamespace::FullName(const char* str) const { return (m_namespace + str); }

//传入一个节点名，返回去除了命名空间的节点名
// TODO提升效率
string DelegateNamespace::PartName(const char* str) const {
  string fullname = str;
  if (!m_namespace.empty()) {
    size_t pos = m_namespace.size();
    if (m_namespace == fullname.substr(0, pos)) {
      return fullname.substr(pos);
    }
  }
  return fullname;
}

}  // namespace xboard
}  // namespace xbrother