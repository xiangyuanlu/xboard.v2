#pragma once

#include "third_party/xpack/json.h"

namespace xbrother {

	//控制数据库行为的选项
	struct DbOptionConf {
		size_t write_buffer_size;			//缓存无序日志数据的大小（单位字节），实际消耗2倍内存，缓存越大写性能越强，同时下次打开DB恢复时间越长
		int max_open_files;					//最大打开文件数量，当DB数据量很大时需调大此参数
		size_t block_cache_size;			//磁盘块在内存中的缓存大小，以提升读性能，缓存的是未压缩的数据，采用LRU策略
		size_t block_size;					//磁盘块大小，对应未压缩数据，如果开启压缩，从磁盘读取的数据块会小一些
		size_t max_file_size;				//每个文件最大磁盘占用（单位字节），如果是大块文件系统或数据量超大，可调大此参数，缺点是compact耗时变长、性能受影响
		bool compression;					//是否开启Snappy压缩，减少磁盘占用、提升写性能
		int bits_per_key;					//BloomFilter过滤策略中每个key占用位长度，以减少磁盘读

		XPACK(O(write_buffer_size,max_open_files,block_cache_size,block_size,max_file_size,compression,bits_per_key));
	};;

	//控制读操作的选项
	struct ReadOptionConf {
		bool verify_checksums;				//读数据时是否进行校验
		bool fill_cache;					//迭代器读取数据时是否缓存，如果大量扫描建议设置false

		XPACK(O(verify_checksums,fill_cache));
	};

	//控制写操作的选项
	struct WriteOptionConf {
		bool sync;							//是否同步写，开启后写性能下降，不开启则一旦机器崩溃，最近一些数据会丢失

		XPACK(O(sync));
	};

	//leveldb配置
	struct LevelDBConf {
		DbOptionConf DbOption;
		ReadOptionConf ReadOption;
		WriteOptionConf WriteOption;

		XPACK(O(DbOption,ReadOption,WriteOption));
	};

} // namespace xbrother
