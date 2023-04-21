#pragma once
#include <cinatra.hpp>
#include <string>

#include "third_party/xpack/thirdparty/rapidxml/rapidxml.hpp"
#include "third_party/xpack/xml.h"

namespace xbrother {
namespace xboard {

#define MAX_CLIENT_NUM 4
#define REQUEST_TIME_OUT 10

//报文类型
struct PkType {
  std::string Name;  //类型名
  std::string Code;  //类型码，可能没有
};

class MessageDefine {
 public:
  constexpr static const char* Request = "Request";
  constexpr static const char* Response = "Response";
  inline static const std::string XML_DEFINE =
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
};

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

 protected:
  std::string m_data;  //缓存
};

class SerialXML : public SerialObject {
 public:
  SerialXML() = default;
  SerialXML(const std::string& str) : SerialObject(str) {}
  virtual ~SerialXML() = default;
  //从参数对象
  template <class T>
  SerialXML(T&& obj, const std::string& nodeName) {
    m_data = xpack::xml::encode(obj, nodeName);
  }

  template <class T>
  void GetObject(T& obj) {
    xpack::xml::decode(m_data, obj);
  }
};

struct SoapResponse {
  std::shared_ptr<SerialXML> userData;
  cinatra::status_type status;
  SoapResponse() : userData(nullptr), status(SoapStatus::init) {}
  SoapResponse(const std::shared_ptr<SerialXML>& _userData,
               cinatra::status_type _status)
      : userData(_userData), status(_status) {}
};

using SoapStatus = cinatra::status_type;
using UserData = SerialXML;
using XMLDocunemt = rapidxml::xml_document<>;
using XMLNode = rapidxml::xml_node<>;

}  // namespace xboard
}  // namespace xbrother
