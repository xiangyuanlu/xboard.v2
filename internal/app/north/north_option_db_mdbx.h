#pragma once

#ifdef LIBMDBX

#include "internal/app/north/north_option_db.h"
#include "internal/pkg/mdbx/db_manager.h"

namespace xbrother {
	namespace xboard {

		class NorthOptionDBMdbx : public INorthOptionDB {
			public:
				NorthOptionDBMdbx();

				~NorthOptionDBMdbx() override;

				int Init(const std::string &conf);

				int GetAllOption(std::unordered_map<std::string, XnorthOption> &options);

				int UpdateOption(const std::string &id, const XnorthOption &option);

				int DeleteOption(const std::string &id);

			private:
				std::shared_ptr<MDBManager> dbMgr_;			//MDBX管理器
		};

	} // namespace xboard
} // namespace xbrother

#endif
