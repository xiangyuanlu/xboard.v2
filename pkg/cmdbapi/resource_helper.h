#ifndef RESOURCE_HELPER_H
#define RESOURCE_HELPER_H

#include <memory>
#include <unordered_map>

#include "resource.h"

namespace xbrother {
	namespace resource {

		class ResourceHelper {
			public:
				//CMDB客户端单例
				static ResourceHelper& getHelper() {
					static ResourceHelper helper;
					return helper;
				}

				//根据参数初始化CMDB客户端，举例说明：
				/*
					"mode": "http",								//支持json、http、http_ke、grpc
					"path": "resources.json",					//测点文件，当mode=json有效
					"ip": "127.0.0.1",							//CMDB服务的IP，当mode=http、http_ke、grpc有效
					"port": 6500,								//CMDB服务的端口，当mode=http、http_ke、grpc有效
					"retry_times": 3,							//失败重试次数，当mode=http、http_ke、grpc有效
					"timeout": 30000,							//超时时间，当mode=http、http_ke、grpc有效
					"per_count": 2000,							//单次获取CMDB的设备数，当mode=http_ke、grpc有效
					"list_uri": "/api/v3/xboard/device/list",	//获取设备列表接口，当mode=http、http_ke有效
					"info_uri": "/api/v3/xboard/device/info"	//获取设备信息接口，当mode=http、http_ke有效
				*/
				bool Init(const std::unordered_map<std::string, std::string> &params);
				bool Init(const std::string &mode, const std::string &path,
						const std::string &ip, int port, int retry_times,
						int timeout, int per_count, const std::string &list_uri,
						const std::string &info_uri, const std::string &count_uri);

				//获取CMDB客户端
				const std::shared_ptr<IResource> &getResource() const { return resource_; }

				~ResourceHelper() {}
			private:
				std::shared_ptr<IResource> resource_; //CMDB客户端

				ResourceHelper() {}
		};

	} // namespace resource
} // namespace xbrother

#endif //RESOURCE_HELPER_H
