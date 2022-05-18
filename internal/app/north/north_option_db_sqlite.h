#pragma once

#ifdef CMAKE_INCLUDE_NORTH
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif

#include "internal/app/north/north_option_db.h"

namespace xbrother {
	namespace xboard {

		class NorthOptionDBSqlite : public INorthOptionDB {
			public:
				NorthOptionDBSqlite();

				~NorthOptionDBSqlite() override;

				int Init(const std::string &conf);

				int GetAllOption(std::unordered_map<std::string, XnorthOption> &options);

				int UpdateOption(const std::string &id, const XnorthOption &option);

				int DeleteOption(const std::string &id);

			private:
			sqlite3 * db_;      //Sqlite数据库
      sqlite3_stmt *stmt_get_;
      sqlite3_stmt *stmt_update_;
      sqlite3_stmt *stmt_del_;
		};

	} // namespace xboard
} // namespace xbrother

