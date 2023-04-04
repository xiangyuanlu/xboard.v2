// 通过解析WSDL文件或报文模板创建报文模板，收发报文时使用该模板进行解析和组装
//由于SC收发和FSU收发报文不尽相同，需要创建四个模板
/*
模板示例
 <Envelope>
  <Header/>
  <Body>
    <invoke>
      <xmlData>
        <Request>
        </Request>
      </xmlData>
    </invoke>
  </Body>
 </Envelope>
*/
#pragma once
#include <shared_mutex>
#include <string>

#include "tinyxml2.h"

namespace xbrother {
namespace xboard {

enum BServiceType { SCService = 1, FSUService };

// 一级解析收包和组包，接口对象为完整的报文：string/xml_body和<Info>
class BSoap {
 public:
  static BSoap& GetInstance() {
    static BSoap instance;
    return instance;
  }
  BSoap(const BSoap&) = delete;
  BSoap& operator=(const BSoap&) = delete;
  ~BSoap();

 public:
  bool Init();

  bool CreateTemplate(BServiceType sType);

  tinyxml2::XMLElement* GetSCRequest(const std::string_view& strBody,
                                     tinyxml2::XMLDocument& xmlBody,
                                     std::pair<string, int>& pkType);

  tinyxml2::XMLElement* BuildSCResponse(tinyxml2::XMLDocument& xmlBody,
                                        const std::pair<string, int>& pkType);

  tinyxml2::XMLElement* BuildFSURequest(tinyxml2::XMLDocument& xmlBody,
                                        const std::pair<string, int>& pkType);

  tinyxml2::XMLElement* GetFSUResponse(const std::string_view& strBody,
                                       tinyxml2::XMLDocument& xmlBody,
                                       std::pair<string, int>& pkType);

 private:
  BSoap() = default;

  class SoapTemplate {
   public:
    void SetPath(const std::string& path);

    bool LoadTemplate(const std::string& path);
    bool LoadTemplate();
    void Save();

    tinyxml2::XMLElement* GetInfo(tinyxml2::XMLDocument& targetBody,
                                  std::pair<string, int>& pkType);
    tinyxml2::XMLElement* BuildInstance(tinyxml2::XMLDocument& targetBody,
                                        const std::pair<string, int>& pkType);

   public:
    tinyxml2::XMLDocument xmlBody;  //模板body
    std::shared_mutex mtx;          //模板锁,供外层访问时使用
    int dataIndex;         //(Request/Response)节点层级,单节点时为1
    bool available;        //模板可用性
    std::string dataName;  //(Request/Response)节点名称
   private:
    std::string m_path;  //存储位置
  };

  //减少使用map的耗时
  SoapTemplate m_SCReqTemplate;    // SC/第三方向FSU发包
  SoapTemplate m_SCRespTemplate;   // SC/第三方收到FSU的回包
  SoapTemplate m_FSUReqTemplate;   // FSU向SC/第三方发包
  SoapTemplate m_FSURespTemplate;  // FSU收到SC/第三方的回包

  std::string m_SCServiceWSDL;   // SCService WSDL文件路径
  std::string m_FSUServiceWSDL;  // FSUService WSDL文件路径
};
}  // namespace xboard
}  // namespace xbrother
