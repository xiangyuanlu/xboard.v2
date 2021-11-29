//
// Created by zhangyongchang on 2019/6/14.
//

#ifndef MODBUS_RESOURCE_HELPER_H
#define MODBUS_RESOURCE_HELPER_H

#include <memory>
#include <unordered_map>

#include "resource.h"

namespace xbrother {
namespace resource {
class ResourceHelper {
  public:
	static ResourceHelper& getHelper() {
	  static ResourceHelper helper;
	  return helper;
	}

	bool Init(std::unordered_map<std::string, std::string> &params){
	  IResource* res = CreateResource(params);
	  if (res == nullptr) {
		return false;
	  }
	  resource_.reset(res);
	  return true;
	}

	const std::shared_ptr<IResource> &getResource() const {
	  return resource_;
	}

	~ResourceHelper(){}
  private:
	std::shared_ptr<IResource> resource_;

	ResourceHelper() {}
};
} // namespace resource
} // namespace xbrother

#endif //MODBUS_RESOURCE_HELPER_H
