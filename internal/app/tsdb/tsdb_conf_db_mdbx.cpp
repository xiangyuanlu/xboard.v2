#ifdef LIBMDBX

#include "internal/app/tsdb/tsdb_conf_db_mdbx.h"

#include "internal/pkg/config/mdbxconf.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		TsdbConfDBMdbx::TsdbConfDBMdbx() {
		}

		TsdbConfDBMdbx::~TsdbConfDBMdbx() {
		}

		int TsdbConfDBMdbx::Init(const std::string &conf) {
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

		int TsdbConfDBMdbx::UpdateConf(const StorageDynamicConf &dynamicConf) {
			//设置TSDB配置数据库
			int ret = dbMgr_->Update(DBTAG_TSDB_CONFIG, "tsdb_config", xpack::json::encode(dynamicConf));
			if (ret != SUCCESS_X) {
				Error("Update tsdb_config failed:{}", getErrMsg(ret));
				return ret;
			}

			return SUCCESS_X;
		}

		int TsdbConfDBMdbx::GetConf(StorageDynamicConf &dynamicConf) {
			//TSDB配置数据库最多只有一条数据
			std::string data;
			int ret = dbMgr_->Search(DBTAG_TSDB_CONFIG, "tsdb_config", data);
			if (ret != SUCCESS_X) {
				Error("Search tsdb_config failed:{}", getErrMsg(ret));
				return ret;
			}

			//TSDB配置数据库有数据则反序列化
			if (data.empty()) return NOT_EXIST_ERROR;
			xpack::json::decode(data, dynamicConf);
			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother

#endif
