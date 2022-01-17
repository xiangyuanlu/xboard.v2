#include "pkg/cmdbapi/resource_helper.h"
#include "pkg/cmdbapi/cmjson.h"
#include "pkg/cmdbapi/cm_http.h"
#include "pkg/cmdbapi/cm_http_ke.h"
#include "pkg/cmdbapi/cm_grpc.h"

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

			//通过API网关从KE的CMDB获取配置
			if (params.at("mode") == "http_ke") {
				CMHttpKE * res = new CMHttpKE();
				if (!res->Init(params)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			//通过grpc从KE的CMDB获取配置
			if (params.at("mode") == "grpc") {
				CMGrpc * res = new CMGrpc();
				if (!res->Init(params)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			return false;
		}

		bool ResourceHelper::Init(const std::string &mode, const std::string &path,
				const std::string &ip, int port, int retry_times,
				int timeout, int per_count, const std::string &list_uri,
				const std::string &info_uri, const std::string &count_uri) {
			//获取访问CMDB的方式
			if (mode.empty()) {
				return false;
			}

			//从文件读取配置
			if (mode == "json") {
				Cmjson *res = new Cmjson();
				if (!res->Init(path, ip, port, retry_times, timeout,
							per_count, list_uri, info_uri, count_uri)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			//从彩虹C02的xweb获取配置
			if (mode == "http") {
				CMHttp *res = new CMHttp();
				if (!res->Init(path, ip, port, retry_times, timeout,
							per_count, list_uri, info_uri, count_uri)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			//通过API网关从KE的CMDB获取配置
			if (mode == "http_ke") {
				CMHttpKE * res = new CMHttpKE();
				if (!res->Init(path, ip, port, retry_times, timeout,
							per_count, list_uri, info_uri, count_uri)) {
					delete res;
					return false;
				}
				resource_.reset(res);
				return true;
			}

			//通过grpc从KE的CMDB获取配置
			if (mode == "grpc") {
				CMGrpc * res = new CMGrpc();
				if (!res->Init(path, ip, port, retry_times, timeout,
							per_count, list_uri, info_uri, count_uri)) {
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
