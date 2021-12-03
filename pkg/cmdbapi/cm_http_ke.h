#ifndef XBOARD_CM_HTTP_KE_H
#define XBOARD_CM_HTTP_KE_H

#include <memory>
#include <vector>
#include <mutex>

#include "resource.h"

namespace xbrother {
	namespace resource {

		class CMHttpKE : public IResource{
			public:
				CMHttpKE();

				~CMHttpKE() override;

				bool Init(const std::unordered_map<std::string, std::string> &params);

				std::shared_ptr<BoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

				bool GetAllBoards(BoardItems &items) override;

				void AddBoard(const BoardItem &info) override;

				void DelBoard(const std::string &resource_id) override;

			private:
				int port_;						//端口
				int timeout_;					//超时
				int retry_times_;				//重试次数
				int per_count_;					//单词获取设备数
				std::string addr_;				//IP
				std::string list_uri_;			//获取设备列表API
				std::string info_uri_;			//获取设备信息API
				std::shared_ptr<BoardItems> bis;//设备列表
				std::mutex lock_;				//设备列表互斥锁

				void getInfo(const std::string &resourceID, std::string &info);

				bool getList(int num, int size, std::string &info);
		};

	} // namespace resource
} // namespace xbrother

#endif //XBOARD_CM_HTTP_KE_H
