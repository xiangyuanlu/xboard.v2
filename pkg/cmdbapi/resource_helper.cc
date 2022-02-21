#include "pkg/cmdbapi/resource_helper.h"
#include "pkg/cmdbapi/cmjson.h"
#include "pkg/cmdbapi/cm_http.h"
#include "pkg/cmdbapi/cm_http_ke.h"
#ifdef GRPC
#include "pkg/cmdbapi/cm_grpc.h"
#endif

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace resource {

		//根据参数初始化CMDB客户端
		int ResourceHelper::Init(const std::unordered_map<std::string, std::string> &params) {
			//获取访问CMDB的方式
			auto it = params.find("mode");
			if (it == params.end()) {
				return NOT_EXIST_ERROR;
			}

			if (it->second == "json") {//从文件读取配置
				resource_ = std::make_shared<Cmjson>();
			} else if (it->second == "http") {//从彩虹C02的xweb获取配置
				resource_ = std::make_shared<CMHttp>();
			} else if (it->second == "http_ke") {//通过API网关从KE的CMDB获取配置
				resource_ = std::make_shared<CMHttpKE>();
#ifdef GRPC
			} else if (it->second == "grpc") {//通过grpc从KE的CMDB获取配置
				resource_ = std::make_shared<CMGrpc>();
#endif
			} else {//不支持的模式
				return PARAMS_ERROR;
			}

			return resource_->Init(params);
		}

		int ResourceHelper::Init(const std::string &mode, const std::string &path,
				const std::string &ip, int port, int retry_times,
				int timeout, int per_count, const std::string &list_uri,
				const std::string &info_uri, const std::string &count_uri) {
			//获取访问CMDB的方式
			if (mode.empty()) {
				return PARAMS_ERROR;
			}

			if (mode == "json") {//从文件读取配置
				resource_ = std::make_shared<Cmjson>();
			} else if (mode == "http") {//从彩虹C02的xweb获取配置
				resource_ = std::make_shared<CMHttp>();
			} else if (mode == "http_ke") {//通过API网关从KE的CMDB获取配置
				resource_ = std::make_shared<CMHttpKE>();
#ifdef GRPC
			} else if (mode == "grpc") {//通过grpc从KE的CMDB获取配置
				resource_ = std::make_shared<CMGrpc>();
#endif
			} else {//不支持的模式
				return PARAMS_ERROR;
			}

			return resource_->Init(path, ip, port, retry_times, timeout,
					per_count, list_uri, info_uri, count_uri);
		}

	} // namespace resource
} // namespace xbrother
