#pragma once
#include <string>

//提供给平台的通用接口，支持扩展接口的调用在平台上行和下行传递
class IAdvancedRPC {
 public:
  //通用南向接口
  /*requestJson格式：
  {param:识别参数，
   url:调用接口名，
   requestBody:请求体
   }
  */
  virtual int AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) = 0;

  //通用北向接口
  virtual int AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) = 0;
};
