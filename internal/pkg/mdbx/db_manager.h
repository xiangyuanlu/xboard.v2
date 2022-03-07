#pragma once

#include <mutex>
#include <string>
#include <unordered_map>

#include "third_party/libmdbx/mdbx.h"

namespace xbrother {

		//数据库Tag
		enum {
			DBTAG_NORTH_OPTION = 0,		//北向选项数据库
			DBTAG_TSDB_CONFIG = 1		//TSDB配置数据库
		};

		class MDBManager {
			public:
				MDBManager();

				~MDBManager();

				//初始化数据库管理器
				//--path数据库目录
				int Init(const std::string &path);

				//获取数据库所有数据
				//--tag数据库Tag
				//--kv数据库所有数据
				int GetAll(int tag, std::unordered_map<std::string, std::string> &kv);

				//更新数据库对应key-value
				//--tag数据库Tag
				//--k字段key
				//--v字段value
				int Update(int tag, const std::string &k, const std::string &v);

				//获取数据库对应key的value
				//--tag数据库Tag
				//--k字段key
				//--v字段value
				int Search(int tag, const std::string &k, std::string &v);

				//删除数据库对应key的value
				int Delete(int tag, const std::string &k);

			private:
				//根据tag定位数据库dbi
				int findDBIByTag(int tag, MDBX_dbi &dbi);

			private:
				MDBX_env * env_;
				std::unordered_map<std::string, MDBX_dbi> nameToDBI_;
				std::mutex nameToDBILock_;
		};

} // namespace xbrother
