#pragma once
#include <string>

namespace xbrother {
namespace xboard {

#define MAX_CLIENT_NUM 4
#define DEFAULT_PROCESS_THREAD_NUM 4
#define REQUEST_TIME_OUT 10

//状态码:cinatra的status_type(http状态码)+拓展
enum SoapStatusCode {
  //基础http状态码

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
  service_unavailable = 503,

  //拓展

  decode_error = 1001
};

class MessageDefine {
 public:
  constexpr static const char* Request = "Request";
  constexpr static const char* Response = "Response";
  inline static const std::string XML_DEFINE = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
};

}  // namespace xboard
}  // namespace xbrother
