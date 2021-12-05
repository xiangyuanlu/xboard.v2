#ifndef XBOARD_CM_HTTP_H
#define XBOARD_CM_HTTP_H

#include <mutex>
#include <memory>
#include <unordered_map>

#include "resource.h"

namespace xbrother {
	namespace resource {

		class CMHttp : public IResource {
			public:
				CMHttp();

				~CMHttp() override;

				bool Init(const std::unordered_map<std::string, std::string> &params);

				std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

				bool GetAllBoards(std::shared_ptr<IBoardItems> &items) override;

				void AddBoard(IBoardItem &info) override;

				void DelBoard(const std::string &resource_id) override;

			private:
				int port_;							//端口
				int timeout_;						//超时
				int retry_times_;					//重试次数
				std::string addr_;					//IP
				std::string list_uri_;				//获取设备列表API
				std::string info_uri_;				//获取设备信息API
				std::shared_ptr<BoardItems> bis;	//设备列表
				std::mutex lock_;					//设备列表互斥锁

				void getInfo(const std::string &resourceID, std::string &info);
		};

	} // namespace resource
} // namespace xbrother

#endif //XBOARD_CM_HTTP_H
