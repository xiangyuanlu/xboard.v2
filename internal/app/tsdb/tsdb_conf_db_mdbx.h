#pragma once

#ifdef LIBMDBX

#include "internal/app/tsdb/tsdb_conf_db.h"
#include "internal/pkg/mdbx/db_manager.h"

namespace xbrother {
	namespace xboard {

		class TsdbConfDBMdbx : public ITsdbConfDB {
			public:
				TsdbConfDBMdbx();

				~TsdbConfDBMdbx() override;

				int Init(const std::string &conf) override;

				int UpdateConf(const StorageDynamicConf &dynamicConf) override;

				int GetConf(StorageDynamicConf &dynamicConf) override;

			private:
				std::shared_ptr<MDBManager> dbMgr_;			//MDBX管理器
		};

	} // namespace xboard
} // namespace xbrother

#endif
