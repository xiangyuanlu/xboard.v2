#pragma once

#include <thread>
#include <deque>
#include <shared_mutex>

#include "internal/app/north/north_impl.h"
#include "internal/app/north/north_plugin_manager.h"
#include "internal/app/north/north_db_manager.h"

#include "internal/app/app.h"
#include "internal/pkg/proto/north/north.grpc.pb.h"
#include "internal/pkg/config/northconf.h"
#include "internal/pkg/broker/broker.h"

#include <stxxl/sequence>

using google::protobuf::Empty;
using internal::pkg::proto::north::XnorthConfigList;
using internal::pkg::proto::north::XnorthConfig;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::PullValueResp;
using internal::pkg::proto::common::PostControlReq;

namespace xbrother {
	namespace xboard {

		class NorthApp : public IApp, public INorthPlatform {
			public:
				NorthApp();

				~NorthApp() override;

				static NorthApp * GetInstance();

				int Init(IAppContext * cfg) override;

				int Start() override;

				int Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override;

				int Control(const std::string &spot_id, const std::string &value) override;

			public:
				//RPC接口
				int GetXnorthList(const Empty* request, XnorthConfigList* response);
				int PostXnorth(const XnorthConfig* request, XnorthConfig* response);
				int GetValue(const ResourceIDs* request, PullValueResp* response);
				int Control(const PostControlReq* request, Empty* response);

			private:
				//创建所有的北向代理
				int createNorths();

				//释放所有的北向代理
				int destroyNorths();

				//返回已创建的北向代理或者创建北向代理
				int createNorthIfNotExist(const std::string &protocol, std::shared_ptr<Northor> &northor);

				//初始化北向代理
				int initNorth(const std::shared_ptr<Northor> &northor, const NorthorConf * conf);

				//根据北向代理名定位北向代理
				std::shared_ptr<Northor> findNorthByName(const std::string &northName);

				//根据北向代理名设置北向代理
				void setNorthByName(const std::string &northName, const std::shared_ptr<Northor> &northor);

				//获取所有的北向代理
				void getAllNorth(std::vector<std::string> &northNames, std::vector<std::shared_ptr<Northor>> &northors);

				//设置北向代理更新标志
				void setNorthUpdateFlag(bool flag);

				//数据推送函数
				void pushFunc(int threadNum);

				//数据重推函数
				void pushRetryFunc();

			private:
				static NorthApp * g_pNorthApp;											//北向服务单例
				std::atomic<bool> isStarted;											//服务启动标志
				std::shared_ptr<NorthConf> cfg_;										//服务配置
				std::shared_ptr<NorthPluginManager> pluginMgr_;							//北向插件管理器
				std::shared_ptr<NorthDBManager> dbMgr_;									//北向DB管理器
				std::unordered_map<std::string, std::shared_ptr<Northor>> nameToNorth_;	//北向代理名与北向映射
				std::shared_mutex nameToNorthLock_;										//映射互斥锁
				std::vector<std::thread> northPushThreadPool_;							//北向推送线程池
				std::deque<std::atomic<bool>> northUpdateFlag_;							//北向代理更新标志
				std::atomic<bool> northPushThreadPoolStatus_;							//北向推送线程池状态
				std::shared_ptr<IQueue> valueQueue_;									//上游的数据队列
				//std::shared_ptr<IQueue> eventQueue_;									//上游的事件队列
				ISouthPlatform * collectApp_;											//上游的采集业务
				std::thread pushFailRetryThread_;										//推送失败重试线程
				std::atomic<bool> pushFailRetryThreadStatus_;							//推送失败重试线程状态
				stxxl::sequence<std::string> pushValueFailQueue_;						//推送数据失败队列
				//stxxl::sequence<std::string> pushEventFailQueue_;						//推送事件失败队列
		};

#ifdef __cplusplus
		extern "C" {
#endif
			IApp * CreateApp();
#ifdef __cplusplus
		}
#endif

	} //namespace xboard
} //namespace xbrother
