#pragma once

#include "third_party/libmdbx/mdbx.h"

namespace xbrother {
	namespace xboard {

		//数据库Tag
		enum {
			DBTAG_OPTION = 0
		};

		class NorthDBManager {
			public:
				NorthDBManager();

				~NorthDBManager();

				//初始化数据库管理器
				//--path数据库目录
				//--dbs数据库列表
				int Init(const std::string &path, const std::vector<std::string> &dbs);

				//获取数据库所有数据
				//--tag数据库Tag
				//--kv数据库所有数据
				int GetAll(int tag, std::unordered_map<std::string, std::string> &kv);

			private:
				//根据tag定位数据库dbi
				int findDBIByTag(int tag, MDBX_dbi &dbi);

			private:
				MDBX_env * env_;
				std::unordered_map<std::string, MDBX_dbi> nameToDBI_;
				std::mutex nameToDBILock_;
		};

	} // namespace xboard
} // namespace xbrother
