#include "third_party/xpack/xml.h"
#include "user_data.h"

namespace xbrother {
namespace xboard {

template <class T>
SerialXML::SerialXML(T&& obj, const std::string& nodeName) {
  m_data = xpack::xml::encode(obj, nodeName);
}

template <class T>
void SerialXML::GetObject(T& obj) {
  xpack::xml::decode(m_data, obj);
}

}  // namespace xboard
}  // namespace xbrother