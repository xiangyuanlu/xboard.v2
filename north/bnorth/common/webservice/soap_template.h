/*
Soap模板，以DOM形式缓存模板内容
模板分为前后部分，最深的子节点必须是一个完整的节点，以方便插值
模板示例
m_header:  <Envelope><Header/><Body><invoke><xmlData>
m_footer:   </xmlData></invoke></Body></Envelope>
*/
#pragma once

#include <atomic>
#include <shared_mutex>

#include "third_party/xpack/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

class SoapTemplate {
 public:
  SoapTemplate() = default;

  SoapTemplate(std::string templateBody);

  bool ParseFile(const std::string& path);

  bool Parse(std::string templateBody);

  bool Parse(const rapidxml::xml_document<>& sourceDoc);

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

 private:
  std::string m_path;  //存储位置
};

}  // namespace xboard
}  // namespace xbrother