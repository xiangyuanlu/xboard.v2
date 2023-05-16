#pragma once
#include <string>

namespace xbrother {
namespace xboard {

#define MAX_CLIENT_NUM 4
#define DEFAULT_PROCESS_THREAD_NUM 4
#define REQUEST_TIME_OUT 10

//配置json中的key
#define SOAP_INPUT_TEMPLATE "SU_inputTemplate"
#define SOAP_OUTPUT_TEMPLATE "SU_outputTemplate"
//请求地址后缀，不含ip、端口
#define SOAP_SERVER_ADDRESS "SU_address"
#define SOAP_SERVER_PORT "SU_port"
#define SOAP_SERVER_PASSWORD "registerPassword"
#define SOAP_SERVER_WHITE_LIST "whiteList"

//状态码直接使用cinatra的status_type
enum SoapStatusCode {
  init,
  switching_protocols = 101,
  ok = 200,
  created = 201,
  accepted = 202,
  no_content = 204,
  partial_content = 206,
  multiple_choices = 300,
  moved_permanently = 301,
  moved_temporarily = 302,
  not_modified = 304,
  temporary_redirect = 307,
  bad_request = 400,
  unauthorized = 401,
  forbidden = 403,
  not_found = 404,
  conflict = 409,
  internal_server_error = 500,
  not_implemented = 501,
  bad_gateway = 502,
  service_unavailable = 503
};

class MessageDefine {
 public:
  constexpr static const char* Request = "Request";
  constexpr static const char* Response = "Response";
  inline static const std::string XML_DEFINE = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
};

struct TemplateConf {
  std::string inputTemplate;   //输入(请求)参数模板内容
  std::string outputTemplate;  //输出(回复)参数模板内容
};

//服务配置(页面参数
struct SoapServerConf {
  std::string address;
  std::string port;
  std::string password;
  std::vector<std::string> whiteList;
  TemplateConf msgTempConf;
};

}  // namespace xboard
}  // namespace xbrother
