#pragma once

#include <stdio.h>
#include <iostream>
#include <string>
#include <string.h>
#include <map>
#include <vector>
#include <list>
#include <mutex>

using namespace std;

enum E_ERROR_XTSDB {
    XTSDB_ERROR_NONE = 0,
    XTSDB_ERROR_PARAM,

    XTSDB_OPEN_FAIL,
    XTSDB_READ_FAIL,
    XTSDB_IOERR,
    XTSDB_WRITE_FAIL,
    XTSDB_FILE_NOT_EXIST,
    XTSDB_FILE_CHECK_FAILED,
    XTSDB_IDX_NOT_FOUND,
    XTSDB_SPOT_NOT_FOUND,
    XTSDB_RECORD_EXIST,
    XTSDB_NODATA,
    XTSDB_COMPRESS_ERROR,
    XTSDB_UNCOMPRESS_ERROR,
    XTSDB_PAGE_ERROR,

    XTSDB_UNKNOWN = 99
};

enum XTSDB_VALUE_TYPE {
    VAL_NULL = 0,
    VAL_BOOL = 1,     // bool
    VAL_INT64 = 2,     // 8字节 bigint
    VAL_DATETIME = 3,    // 时间戳 8字节
    VAL_DOUBLE = 4,     // 8字节 双精度浮点型
    VAL_STRING = 5,     // 字符串
    VAL_BLOB = 6,     // 二进制
};

/*********************************Struct**************************************/
/*xtsdb config*/
struct TConfigParam {
    int iSpotMemoryTimeInterval; //测点存储周期
    int iMaxSpotMemoryCount;//单个测点在内存中存储的数据个数
    int iMaxSearchTimeLength;//单次读的最大时间，以免运算量过大，导致堆异常、性能下降等问题
    int iMaxSearchPointCount;//单次读的最大测点数量，以免运算量过大，导致堆异常、性能下降等问题
    int iMaxPersistenceTime;//持久化最大时间(单位：天)
    bool bStorage;//是否存储历史数据
    string sPersistenceDir;//持久化路径
    string sConfigFilePath;//配置文件路径，存放默认的配置文件，json
};

/*Param from web*/
struct TWebParam {
    int iTsStart;//开始时间
    int iTsEnd;//结束时间
    string SpotId;//测点Id
};

struct TDataUnit {
    string sPointId;//测点Id
    int iTstamp;//时间
    char dataType;//值类型
    union val {
        bool boolVal;
        int int32Val;
        float floatVal;
    } val_;
};
