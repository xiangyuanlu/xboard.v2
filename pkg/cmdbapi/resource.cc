#include "resource.h"

#include "cmjson.h"
#include "cm_http.h"
#include "cm_http_ke.h"

namespace xbrother {
namespace resource {
IResource *CreateResource(std::unordered_map<std::string, std::string> &params) {
  if (params.find("mode") == params.end()) {
    return nullptr;
  }
  if (params["mode"] == "json") {
    Cmjson *resource = new Cmjson(params.find("path") == params.end() ? "../config/resources.json" : params["path"]);
    if (!resource->Init()) {
      delete resource;
      return nullptr;
    }
    return resource;
  }
  if (params["mode"] == "http") {
    CMHttp *resource = new CMHttp();
    if (!resource->Init(params)) {
      delete resource;
      return nullptr;
    }
    return resource;
  }
  if (params["mode"] == "http_ke") {
    CMHttpKE * resource = new CMHttpKE();
    if (!resource->Init(params)) {
      delete resource;
      return nullptr;
    }
    return resource;
  }
  return nullptr;
}

} // namespace resource
} // namespace xbrother