#ifdef LIBMDBX

#include "internal/app/north/north_option_db_mdbx.h"

#include "internal/pkg/config/mdbxconf.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using google::protobuf::util::MessageToJsonString;
using google::protobuf::util::JsonStringToMessage;
using google::protobuf::stringpiece_internal::StringPiece;
using google::protobuf::util::Status;

namespace xbrother {
	namespace xboard {

		NorthOptionDBMdbx::NorthOptionDBMdbx() {
		}

		NorthOptionDBMdbx::~NorthOptionDBMdbx() {
		}

		int NorthOptionDBMdbx::Init(const std::string &conf) {
			int ret = 0;

			//解析MDBX配置文件
			std::shared_ptr<MDBXConf> cfg = std::make_shared<MDBXConf>();
			xpack::json::decode_file(conf, *cfg);

			//初始化MDBX管理器
			dbMgr_ = std::make_shared<MDBManager>();
			if (!dbMgr_ || SUCCESS_X != (ret = dbMgr_->Init(cfg->path))) {
				Error("mdbx manager init failed:{}", getErrMsg(ret));
				return DB_INIT_ERROR;
			}
			Info("mdbx manager init success");

			return SUCCESS_X;
		}

		int NorthOptionDBMdbx::GetAllOption(std::unordered_map<std::string, XnorthOption> &options) {
			//获取北向选项数据库所有数据
			std::unordered_map<std::string, std::string> kv;
			int ret = dbMgr_->GetAll(DBTAG_NORTH_OPTION, kv);
			if (ret != SUCCESS_X) {
				Error("GetAll dbTag:{} failed:{}", DBTAG_NORTH_OPTION, getErrMsg(ret));
				return ret;
			}

			Status status;
			XnorthOption option;
			for (auto & it : kv) {
				//北向代理选项反序列化
				status = JsonStringToMessage(StringPiece(it.second.c_str(), it.second.size()), &option);
				if (status.ok()) {
					options[it.first] = option;
				} else {
					Error("JsonStringToMessage failed:{}", status.ToString());
					return PROTOBUF_PARSE_ERROR;
				}
			}

			return SUCCESS_X;
		}

		int NorthOptionDBMdbx::UpdateOption(const std::string &id, const XnorthOption &option) {
			//北向代理选项序列化
			int ret = 0;
			std::string optionData;
			Status status = MessageToJsonString(option, &optionData);
			if (status.ok()) {
				//存储代理选项，选项id为key，选项序列化结果为value
				ret = dbMgr_->Update(DBTAG_NORTH_OPTION, id, optionData);
				if (ret != SUCCESS_X) {
					Error("Update option:{} failed:{}", optionData, getErrMsg(ret));
					return ret;
				}
				Info("Update option:{} success", optionData);
			} else {
				Error("MessageToJsonString failed:{}", status.ToString());
				return PROTOBUF_SERIAL_ERROR;
			}

			return SUCCESS_X;
		}

		int NorthOptionDBMdbx::DeleteOption(const std::string &id) {
			//删除代理选项
			int ret = dbMgr_->Delete(DBTAG_NORTH_OPTION, id);
				if (ret != SUCCESS_X) {
					Error("Delete optionID:{} failed:{}", id, getErrMsg(ret));
					return ret;
				}
				Info("Delete optionID:{} success", id);

			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother

#endif
