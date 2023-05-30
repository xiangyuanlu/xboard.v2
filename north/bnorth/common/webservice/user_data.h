#pragma once

#include <string>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

/*
消息数据体
是真正或者最直接使用到的消息参数，能够直接在string和参数结构体进行互相转换
封装的意义在于能够直接使用函数模板实现序列化和反序列化方法，并且支持进一步加工成Soap消息的多态
 */
class SerialObject {
 public:
  SerialObject() = default;
  SerialObject(const std::string& str) : m_data(str) {}
  virtual ~SerialObject() = default;

  inline const std::string& Data() const { return m_data; }
  void SetSerialData(std::string&& strData) { m_data = std::move(strData); }

 protected:
  std::string m_data;  //缓存
};

class SerialXML : public SerialObject {
 public:
  SerialXML() = default;
  virtual ~SerialXML() = default;
  //从参数对象
  template <class T>
  SerialXML(T&& obj, const std::string& nodeName = "Info") {
    m_data = xpack102::xml::encode(obj, nodeName);
  }

  //从参数对象,自定义分隔符号长度和分隔符号
  template <class T>
  SerialXML(T&& obj, int indentCount, char indentChar, const std::string& nodeName = "Info") {
    m_data = xpack102::xml::encode(obj, nodeName, 0, indentCount, indentChar);
  }

  template <class T>
  void GetObject(T& obj) {
    xpack102::xml::decode(m_data, obj);
  }
};

using UserData = SerialXML;

}  // namespace xboard
}  // namespace xbrother