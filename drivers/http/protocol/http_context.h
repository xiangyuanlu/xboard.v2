#include <string>
#include <map>

class HttpContext{
public:
  static HttpContext& Instance() {
    static HttpContext httpContext;
    return httpContext;
  }
private:
  HttpContext() = default;
  ~HttpContext() =default;
  HttpContext(const HttpContext&) = delete;
  HttpContext& operator=(const HttpContext&) = delete;

public:
  std::map<std::string, std::string> reqArgs; // 记录某个测点（http请求）请求参数的变化，比如门禁事件的索引
};