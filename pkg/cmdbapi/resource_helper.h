#ifndef RESOURCE_HELPER_H
#define RESOURCE_HELPER_H

#include <memory>
#include <unordered_map>

#include "resource.h"

namespace xbrother {
	namespace resource {

		class IResource {
			public:
				IResource() {};

				virtual ~IResource() {};

				//根据测点ID获取CMDB配置
				virtual std::shared_ptr<BoardItem> QueryBoardByResourceID(const std::string &resourceID) = 0;

				//获取所有测点的CMDB配置
				virtual bool GetAllBoards(BoardItems &items) = 0;

				//添加板卡设备
				virtual void AddBoard(const BoardItem &info) = 0;

				//删除板卡设备
				virtual void DelBoard(const std::string &resource_id) = 0;
		};


		class ResourceHelper {
			public:
				//CMDB客户端单例
				static ResourceHelper& getHelper() {
					static ResourceHelper helper;
					return helper;
				}

				//根据参数初始化CMDB客户端，举例说明：
				/*
					"mode": "http",								//支持json、http、http_ke
					"path": "resources.json",					//测点文件，当mode=json有效
					"ip": "127.0.0.1",							//CMDB服务的IP，当mode=http、http_ke有效
					"port": 6500,								//CMDB服务的端口，当mode=http、http_ke有效
					"retry_times": 3,							//失败重试次数，当mode=http、http_ke有效
					"timeout": 30000,							//超时时间，当mode=http、http_ke有效
					"per_count": 2000,							//访问CMDB单词获取的设备数，当mode=http_ke有效
					"list_uri": "/api/v3/xboard/device/list",	//获取设备列表接口，当mode=http、http_ke有效
					"info_uri": "/api/v3/xboard/device/info"	//获取设备信息接口，当mode=http、http_ke有效
				*/
				bool Init(const std::unordered_map<std::string, std::string> &params);

				//获取CMDB客户端
				const std::shared_ptr<IResource> &getResource() const { return resource_; }

				~ResourceHelper(){}
			private:
				std::shared_ptr<IResource> resource_; //CMDB客户端

				ResourceHelper() {}
		};

	} // namespace resource
} // namespace xbrother

#endif //RESOURCE_HELPER_H
