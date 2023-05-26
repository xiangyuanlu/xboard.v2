/*
Soap模板，以string pair形式缓存模板内容
模板示例
m_header:  <Envelope><Header/><Body><invoke><xmlData>
m_footer:   </xmlData></invoke></Body></Envelope>
*/
#pragma once

#include <atomic>
#include <shared_mutex>

#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

class SoapTemplate {
 public:
  SoapTemplate() = default;

  SoapTemplate(std::string templateBody);

  bool ParseFile(const std::string& path);

  bool Parse(std::string templateBody);

  bool Parse(const rapidxml::xml_document<>& sourceDoc);

  std::string GetSourceTemplate();

  std::string Pack(const std::string& msgBody);

  bool Unpack(std::string soapBody, std::string& result);

  void Save();
  void SaveAs(const std::string& path);

 private:
  bool Parse(char* source);
  bool LoadTemplate(const std::string& source);

  std::pair<std::string, std::string> m_content;  //模板内容,header+footer
  std::shared_mutex mtx;                          //模板锁
  std::string dataName;                           //数据节点名称，用于校验等，一般是xmlData/invokeReturn
  int dataDepth;                                  //数据节点层级,用于定位数据，单节点时为1
  std::atomic<bool> available;                    //模板可用性
};

}  // namespace xboard
}  // namespace xbrother