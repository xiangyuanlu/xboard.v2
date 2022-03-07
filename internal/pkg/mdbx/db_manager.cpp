#include "internal/pkg/mdbx/db_manager.h"

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/os/dir.h"

namespace xbrother {

		//数据库名
		static const std::unordered_map<int, std::string> gDBName = {
			{DBTAG_NORTH_OPTION, "north_option"},
			{DBTAG_TSDB_CONFIG, "tsdb_config"}
		};

		MDBManager::MDBManager() : env_(nullptr) {
		}

		MDBManager::~MDBManager() {
			std::lock_guard<std::mutex> lock(nameToDBILock_);
			for (auto & it : nameToDBI_) {
				if (it.second) {
					mdbx_dbi_close(env_, it.second);
				}
			}
			if (env_) mdbx_env_close(env_);
		}

		int MDBManager::Init(const std::string &path) {
			//创建MDBX环境目录
			int ret = 0;
			if (access(path.c_str(), F_OK) != 0) {
				if ((ret = createDir(path.c_str(), 0755)) != 0) {
					Error("createDir {} failed:{}", path, ret);
					return DIR_CREATE_ERROR;
				}
			}

			//创建MDBX环境
			ret = mdbx_env_create(&env_);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_env_create failed:{}", mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//设置数据库最大数量
			ret = mdbx_env_set_maxdbs(env_, gDBName.size());
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_env_set_maxdbs maxdbs:{} failed:{}", gDBName.size(), mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//初始化MDBX环境
			ret = mdbx_env_open(env_, path.c_str(),
					MDBX_ACCEDE | MDBX_COALESCE | MDBX_LIFORECLAIM, 0755);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_env_open path:{} failed:{}", path, mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//启动会话
			MDBX_txn * txn = NULL;
			ret = mdbx_txn_begin(env_, NULL, (MDBX_txn_flags_t)0, &txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_begin failed:{}", mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//打开或创建数据库
			MDBX_dbi dbi = 0;
			for (auto & it : gDBName) {
				ret = mdbx_dbi_open(txn, it.second.c_str(), MDBX_CREATE, &dbi);
				if (ret != MDBX_SUCCESS) {
					if (txn) mdbx_txn_abort(txn); 
					Error("mdbx_dbi_open dbName:{} failed:{}", it.second, mdbx_strerror(ret));
					return MDBX_OP_ERROR;
				}
				nameToDBILock_.lock();
				nameToDBI_[it.second] = dbi;
				nameToDBILock_.unlock();
			}

			//事务落地
			ret = mdbx_txn_commit(txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_commit failed:{}", mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//终止会话
			if (txn) mdbx_txn_abort(txn); 
			return SUCCESS_X;
		}

		int MDBManager::GetAll(int tag, std::unordered_map<std::string, std::string> &kv) {
			//基于tag定位数据库
			MDBX_dbi dbi = 0;
			int ret = findDBIByTag(tag, dbi);
			if (ret != SUCCESS_X) {
				Error("cannot find dbName for {}", tag);
				return ret;
			}

			//启动会话
			MDBX_txn * txn = NULL;
			ret = mdbx_txn_begin(env_, NULL, MDBX_TXN_RDONLY, &txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_begin failed:{}", mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//打开指针
			MDBX_cursor * cursor = NULL;
			ret = mdbx_cursor_open(txn, dbi, &cursor);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_cursor_open failed:{}", mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//指针遍历数据库
			MDBX_val key, data;
			while ((ret = mdbx_cursor_get(cursor, &key, &data, MDBX_NEXT)) == MDBX_SUCCESS) {
				kv[std::string((char*)key.iov_base, key.iov_len)] = std::string((char*)data.iov_base, data.iov_len);
			}
			if (ret != MDBX_SUCCESS) {
				if (ret == MDBX_NOTFOUND) {
					ret = SUCCESS_X;
				} else {
					Error("mdbx_cursor_get failed:{}", mdbx_strerror(ret));
					ret = MDBX_OP_ERROR;
				}
			}

			//释放指针和会话
			if (cursor) mdbx_cursor_close(cursor);
			if (txn) mdbx_txn_abort(txn);
			return ret;
		}

		int MDBManager::Update(int tag, const std::string &k, const std::string &v) {
			//基于tag定位数据库
			MDBX_dbi dbi = 0;
			int ret = findDBIByTag(tag, dbi);
			if (ret != SUCCESS_X) {
				Error("cannot find dbName for {}", tag);
				return ret;
			}

			//准备写数据库的数据
			MDBX_val key, data;
			key.iov_len = k.size();
			key.iov_base = (void*)k.c_str();
			data.iov_len = v.size();
			data.iov_base = (void*)v.c_str();

			//启动会话
			MDBX_txn * txn = NULL;
			ret = mdbx_txn_begin(env_, NULL, (MDBX_txn_flags_t)0, &txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_begin failed:{}", mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//写数据库
			ret = mdbx_put(txn, dbi, &key, &data, (MDBX_put_flags_t)0);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_put k:{} v:{} failed:{}", k, v, mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//事务落地
			ret = mdbx_txn_commit(txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_commit failed:{}", mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//释放会话
			if (txn) mdbx_txn_abort(txn);
			return ret;
		}

		int MDBManager::Search(int tag, const std::string &k, std::string &v) {
			//基于tag定位数据库
			MDBX_dbi dbi = 0;
			int ret = findDBIByTag(tag, dbi);
			if (ret != SUCCESS_X) {
				Error("cannot find dbName for {}", tag);
				return ret;
			}

			//准备读数据库的数据
			MDBX_val key, data;
			key.iov_len = k.size();
			key.iov_base = (void*)k.c_str();

			//启动会话
			MDBX_txn * txn = NULL;
			ret = mdbx_txn_begin(env_, NULL, MDBX_TXN_RDONLY, &txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_begin failed:{}", mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//读数据库
			ret = mdbx_get(txn, dbi, &key, &data);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_get k:{} failed:{}", k, mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//返回数据
			if (data.iov_len > 0) {
				v.assign((const char*)data.iov_base, (size_t)data.iov_len);
			}

			//释放会话
			if (txn) mdbx_txn_abort(txn);
			return ret;
		}

		int MDBManager::Delete(int tag, const std::string &k) {
			//基于tag定位数据库
			MDBX_dbi dbi = 0;
			int ret = findDBIByTag(tag, dbi);
			if (ret != SUCCESS_X) {
				Error("cannot find dbName for {}", tag);
				return ret;
			}

			//准备写数据库的数据
			MDBX_val key;
			key.iov_len = k.size();
			key.iov_base = (void*)k.c_str();

			//启动会话
			MDBX_txn * txn = NULL;
			ret = mdbx_txn_begin(env_, NULL, (MDBX_txn_flags_t)0, &txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_begin failed:{}", mdbx_strerror(ret));
				return MDBX_OP_ERROR;
			}

			//写数据库
			ret = mdbx_del(txn, dbi, &key, NULL);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_put k:{} failed:{}", k, mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//事务落地
			ret = mdbx_txn_commit(txn);
			if (ret != MDBX_SUCCESS) {
				Error("mdbx_txn_commit failed:{}", mdbx_strerror(ret));
				if (txn) mdbx_txn_abort(txn);
				return MDBX_OP_ERROR;
			}

			//释放会话
			if (txn) mdbx_txn_abort(txn);
			return ret;
		}

		int MDBManager::findDBIByTag(int tag, MDBX_dbi &dbi) {
			auto it = gDBName.find(tag);
			if (it == gDBName.end()) return NOT_EXIST_ERROR;
			std::lock_guard<std::mutex> lock(nameToDBILock_);
			auto it2 = nameToDBI_.find(it->second);
			if (it2 == nameToDBI_.end()) return NOT_EXIST_ERROR;
			dbi = it2->second;
			return SUCCESS_X;
		}

} // namespace xbrother
