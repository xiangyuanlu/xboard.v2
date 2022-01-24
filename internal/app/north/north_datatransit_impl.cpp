#include "internal/app/north/north_datatransit_impl.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		NorthDataTransitLocal::NorthDataTransitLocal() : north_(nullptr) {
		}

		NorthDataTransitLocal::~NorthDataTransitLocal() {
		}

		void NorthDataTransitLocal::Init(INorthPlatform * pl, DataTransitConf * dtConf) {
			std::call_once(runOnce_, [=] {
					north_ = pl;
					});
		}

		int NorthDataTransitLocal::GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
			//回调平台接口
			return north_->GetValue(ids, values);
		}

		int NorthDataTransitLocal::Control(const std::string &board_id, const std::string &spot_id,
						const std::variant<int64_t, double, std::string> &value) {
			//回调平台接口
			return north_->Control(board_id, spot_id, value);
		}

		NorthDataTransitRemote::NorthDataTransitRemote() : cfg_(nullptr) {
		}

		NorthDataTransitRemote::~NorthDataTransitRemote() {
		}

		void NorthDataTransitRemote::Init(INorthPlatform * pl, DataTransitConf * dtConf) {
			//准备参数并创建rpc连接池
			std::call_once(runOnce_, [&] {
					cfg_ = dtConf;
					grpcCli_ = std::make_shared<NorthGrpcCli>(cfg_->remote.ip, cfg_->remote.port);
					});
		}

		int NorthDataTransitRemote::GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
			if (grpcCli_ == nullptr) {
				Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return MEMORY_FULL_ERROR;
			}

			int ret = grpcCli_->GetValue(ids, values);
			if (ret != SUCCESS_X) {
				Error("GetValue failed:{}", getErrMsg(ret));
			}
			return ret;
		}

		int NorthDataTransitRemote::Control(const std::string &board_id, const std::string &spot_id,
				const std::variant<int64_t, double, std::string> &value) {
			if (grpcCli_ == nullptr) {
				Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return MEMORY_FULL_ERROR;
			}

			int ret = grpcCli_->Control(board_id, spot_id, value);
			if (ret != SUCCESS_X) {
				Error("Control failed:{}", getErrMsg(ret));
			}
			return ret;
		}

		bool NorthDataTransitRemote::checkAlive(NorthGrpcCli * c) {
			return c->IsAlive();
		}

	} // namespace xboard
} // namespace xbrother
