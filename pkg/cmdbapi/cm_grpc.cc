#include <vector>

#include "pkg/cmdbapi/cm_grpc.h"
#include "pkg/cmdbapi/xcmdb.grpc.pb.h"

#include "third_party/grpc/include/grpcpp/grpcpp.h"

#include "pkg/error/error_code.h"

using grpc::Channel;
using grpc::ClientContext;
using grpc::Status;
using xcmdb::CmdbRequest;
using xcmdb::Resource;
using xcmdb::IDQueryRequest;

class XcmdbClient {
	public:
		explicit XcmdbClient(std::shared_ptr<Channel> channel)
			: stub_(xcmdb::Cmdb::NewStub(channel)) {}

		//rpc ListGetLocalResources(CmdbRequest) returns (stream Resource)
		void ListGetLocalResources(const CmdbRequest& req, std::vector<Resource> &res, Status &status) {
			//建立连接并发送请求
			ClientContext context;
			std::unique_ptr<grpc::ClientReader<xcmdb::Resource>> reader(stub_->ListGetLocalResources(&context, req));

			//流式读取返回结果
			res.clear();
			xcmdb::Resource resource;
			while (reader->Read(&resource)) {
				res.push_back(resource);
			}

			status = reader->Finish();
		}

		//rpc QueryItemByResourceID(IDQueryRequest) returns (Resource)
		void QueryItemByResourceID(const IDQueryRequest &req, Resource &res, Status &status) {
			//建立连接并发送请求
			ClientContext context;
			status = stub_->QueryItemByResourceID(&context, req, &res);
		}

	private:
		std::unique_ptr<xcmdb::Cmdb::Stub> stub_;
};

namespace xbrother {
	namespace resource {

		CMGrpc::CMGrpc() :
			port_(6500),
			timeout_(30000),
			retry_times_(3),
			per_count_(1000),
			addr_("127.0.0.1"),
			bis(std::make_shared<BoardItems4KE>()) {
			}

		CMGrpc::~CMGrpc() {
		}

		int CMGrpc::Init(const std::unordered_map<std::string, std::string> &params) {
			if (params.find("port") != params.end()) {
				port_ = atoi(params.at("port").c_str());
				if (port_ <= 0) {
					port_ = 80;
				}
			}

			if (params.find("ip") != params.end()) {
				addr_ = params.at("ip");
			}

			char buf[64] = {0};
			snprintf(buf, sizeof(buf), "%s:%d", addr_.c_str(), port_);
			ipaddr_ = buf;

			if (params.find("timeout") != params.end()) {
				timeout_ = atoi(params.at("timeout").c_str());
				if (timeout_ <= 0) {
					timeout_ = 30000;
				}
			}

			if (params.find("retry_times") != params.end()) {
				retry_times_ = atoi(params.at("retry_times").c_str());
				if (retry_times_ <= 0) {
					retry_times_ = 3;
				}
			}

			if (params.find("per_count") != params.end()) {
				per_count_ = atoi(params.at("per_count").c_str());
				if (per_count_ <= 0) {
					per_count_ = 2000;
				}
			}

			return SUCCESS_X;
		}

		int CMGrpc::Init(const std::string &path, const std::string &ip, int port, int retry_times,
				int timeout, int per_count, const std::string &list_uri,
				const std::string &info_uri, const std::string &count_uri) {
			port_ = port;
			if (port_ <= 0) {
				port_ = 80;
			}

			addr_ = ip;

			char buf[64] = {0};
			snprintf(buf, sizeof(buf), "%s:%d", addr_.c_str(), port_);
			ipaddr_ = buf;

			timeout_ = timeout;
			if (timeout_ <= 0) {
				timeout_ = 30000;
			}

			retry_times_ = retry_times;
			if (retry_times_ <= 0) {
				retry_times_ = 3;
			}

			per_count_ = per_count;
			if (per_count_ <= 0) {
				per_count_ = 2000;
			}

			return SUCCESS_X;
		}

		std::shared_ptr<IBoardItem> CMGrpc::QueryBoardByResourceID(const std::string &resourceID) {
			if (resourceID.empty()) {
				return nullptr;
			}

			//返回设备对应配置信息
			if (resourceID[0] == 'd') {
				std::lock_guard<std::mutex> lock(lock_);
				for (auto i = bis->boards.begin(); i != bis->boards.end(); i++) {
					if (i->resource_id == resourceID) {
						return std::make_shared<BoardItem4KE>(*i);
					}
				}
				return nullptr;
			}

			//访问xcmdb获取单个设备配置信息
			IDQueryRequest req;
			Resource res;
			Status status;
			req.set_resource_id(resourceID);
			XcmdbClient cli(grpc::CreateChannel(ipaddr_, grpc::InsecureChannelCredentials()));
			for (int i = 0; i < retry_times_; ++i) {
				cli.QueryItemByResourceID(req, res, status);
				if (status.ok()) { //成功则格式转换
					std::shared_ptr<BoardItem4KE> bi = std::make_shared<BoardItem4KE>();
					xpack::json::decode(res.attributes(), *bi);
					bi->resource_id = res.resource_id();
					if (bi->resource_id != resourceID) {
						return nullptr;
					}
					return bi;
				}
			}

			return nullptr;
		}

		int CMGrpc::GetAllBoards(std::shared_ptr<IBoardItems> &items) {
			//访问xcmdb获取全量设备配置信息
			CmdbRequest req;
			std::vector<Resource> res;
			Status status;
			XcmdbClient cli(grpc::CreateChannel(ipaddr_, grpc::InsecureChannelCredentials()));
			cli.ListGetLocalResources(req, res, status);
			if (status.ok()) {//成功则格式转换
				std::shared_ptr<BoardItems4KE> tmpbis = std::make_shared<BoardItems4KE>();
				tmpbis->boards.reserve(res.size());
				for (auto i = res.begin(); i != res.end(); i++) {
					BoardItem4KE bi;
					bi.resource_id = i->resource_id();
					xpack::json::decode(i->attributes(), bi);
					tmpbis->boards.push_back(bi);
				}
				items = tmpbis;
				return SUCCESS_X;
			}
			return status.error_code();
		}

		void CMGrpc::AddBoard(IBoardItem &info) {//此接口对外提供，存在并发修改
			std::lock_guard<std::mutex> lock(lock_);
			bis->boards.push_back(BoardItem4KE(info));
		}

		void CMGrpc::DelBoard(const std::string &resource_id) {//此接口对外提供，存在并发修改
			std::lock_guard<std::mutex> lock(lock_);
			for (auto itr = bis->boards.begin(); itr != bis->boards.end(); ++itr) {
				if (itr->resource_id == resource_id) {
					bis->boards.erase(itr);
					break;
				}
			}
		}

	} // namespace resource
} // namespace xbrother

