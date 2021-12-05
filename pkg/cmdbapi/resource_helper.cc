#include "resource_helper.h"
#include "cmjson.h"
#include "cm_http.h"
#include "cm_http_ke.h"

namespace xbrother {
	namespace resource {

		//根据参数初始化CMDB客户端
		bool ResourceHelper::Init(const std::unordered_map<std::string, std::string> &params) {
			//获取访问CMDB的方式
			if (params.find("mode") == params.end()) {
				return false;
			}

			//从文件读取配置
			if (params.at("mode") == "json") {
				Cmjson *res = new Cmjson();
				if (!res->Init(params)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			//从彩虹C02的xweb获取配置
			if (params.at("mode") == "http") {
				CMHttp *res = new CMHttp();
				if (!res->Init(params)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			//从KE的CMDB获取配置
			if (params.at("mode") == "http_ke") {
				CMHttpKE * res = new CMHttpKE();
				if (!res->Init(params)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			return false;
		}

	} // namespace resource
} // namespace xbrother
