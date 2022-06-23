#include "tsdb_engine_file.h"

#include <dirent.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <fcntl.h>

#include <iomanip>
#include <sstream>
#include <third_party/zstd/lib/zstd.h>

#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/os/dir.h"
#include "pkg/util/os/mount.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {

TsdbEngineFile::TsdbEngineFile() {}

TsdbEngineFile::~TsdbEngineFile() {
    loopRun_ = false;
    while (!loopRun_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (blockBuff_) {
        delete[]blockBuff_;
        blockBuff_ = nullptr;
        blockBuffSize_ = 0;
    }

    if (compressBuff_) {
        delete[]compressBuff_;
        compressBuff_ = nullptr;
        compressBuffSize_ = 0;
    }
}

int TsdbEngineFile::Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const std::string &conf) {
    //判断是否插入TF卡，并获取挂载目录
    std::string mountPath;
    if (!getMountDir(staticConf->persistenceDevice, mountPath) || mountPath.empty()) {
        Error("no TF card");
        return NOT_EXIST_ERROR;
    }

    //数据存储目录不存在则创建
    mainDir_ = mountPath + "/" + staticConf->persistenceDir;
    if (createDir(mainDir_.c_str(), 0755) != 0) {
        Error("createDir dir:{} failed", mainDir_);
        return DIR_CREATE_ERROR;
    }
    Info("TsdbEngineFile create main dir {} success", mainDir_);

    //设置最长存储天数和存储间隔
    maxPersistenceTime_ = dynamicConf->maxPersistenceTime;

    const std::string file_json =
            "{\n"
            "\t\"spot_count\": 10,\n"
            "\t\"compress_type\": \"identity\"\n"
            "}\n";
    //根据环境配置组合生成agents配置
    std::shared_ptr<FileEngineConf> cfg;
    xbrother::EnvVar::GetInstance()->CombineConf<FileEngineConf>(conf, file_json, cfg);
    maxSpotMemoryCount_ = cfg->spot_count;
    compressType_ = CompressType::Identity;
    if (cfg->compress_type == "zstd") {
        compressType_ = CompressType::Zstd;
    }
    Info("TsdbEngineFile compressType {}", compressType_);

    //读取测点信息（必须在初始化内完成）csv
    std::string csv_path = mainDir_ + "/spot.csv";

    do {//加载文件
        if (access(csv_path.c_str(), F_OK) != 0) {
            if (access(mainDir_.c_str(), F_OK) != 0) {
                system(std::string("mkdir -p " + mainDir_).c_str());
            }
            break;
        }

        int tmpHandle = open(csv_path.c_str(), O_LARGEFILE | O_NOATIME | O_RDONLY, 0);
        if (tmpHandle < 0) break;

        struct stat statbuf;
        if (fstat(tmpHandle, &statbuf) < 0) break;

        int fileSize = statbuf.st_size;

        char *buff = new char[fileSize];
        read(tmpHandle, buff, fileSize);
        close(tmpHandle);

        std::string resource_id = "";
        std::string temp_str = "";
        for (int i=0; i<fileSize; i++) {
            if (buff[i] == '\n' || buff[i] == '\r') {
                if (resource_id == "" || temp_str == "") {
                    continue;
                }

                spotMap_[resource_id] = atoi(temp_str.c_str());
                temp_str = "";
                resource_id = "";
            } else if (buff[i] == ',') {
                resource_id = temp_str;
                temp_str = "";
            } else {
                temp_str += buff[i];
            }
        }
        delete []buff;
    } while (false);

    //启动文件存储处理线程
    loopRun_ = true;
    std::thread taskThread(&TsdbEngineFile::SaveToFileLoop, this);
    taskThread.detach();

    return SUCCESS_X;
}

int TsdbEngineFile::Search(std::vector<std::string> &res, uint64_t begin, uint64_t end,
                              std::unordered_map<std::string, std::vector<SpotValue>> &res2values) {
    if (end < begin) return PARAMS_ERROR;
    if (res.size() == 0) return SUCCESS_X;

    //对测点列表升序排序
    std::sort(res.begin(), res.end());

    //检索对于测点id映射值
    std::map<uint16_t, std::string> resMap;
    for (auto &s : res) {
        auto id = FindIdByResourceId(s, false);
        if (id > 0) {
            resMap[id] = s;
        }
    }
    if (resMap.size() == 0) return PARAMS_ERROR;

    //根据时间筛选文件
    std::vector<std::string> files;
    ScanDir(begin, end, files);

    int spotUnitSize = sizeof(float) + sizeof(uint16_t);

    auto ParseData = [&] (char *blockData, uint32_t dataLen, uint16_t spotUnitCount, uint16_t maxSportId) {
        uint64_t offset = 0;
        int spotBlockSize = spotUnitSize * spotUnitCount + sizeof(uint32_t) + sizeof(uint16_t)*2;
        for (auto &iter : resMap) {
            if (iter.first > maxSportId) continue;
            //根据id查询偏移量
            offset = spotBlockSize*iter.first;
            if (offset > dataLen) offset = dataLen - spotBlockSize;
            bool isFind = true;
            while (true) {
                if (offset + spotBlockSize > dataLen) {
                    isFind = false;
                    break;
                }
                uint16_t id;
                memcpy(&id, blockData + offset, sizeof(uint16_t));
                if (id == iter.first) break;

                if (id < iter.first) {
                    if (offset >= dataLen) {
                        isFind = false;
                        break;
                    }
                    offset += spotBlockSize;
                    memcpy(&id, blockData + offset, sizeof(uint16_t));
                    if (id == iter.first) break;
                    if (id > iter.first) {
                        isFind = false;
                        break;
                    }
                }
                if (id > iter.first) {
                    if (offset < spotBlockSize) {
                        isFind = false;
                        break;
                    }
                    offset -= spotBlockSize;
                    memcpy(&id, blockData + offset, sizeof(uint16_t));
                    if (id == iter.first) break;
                    if (id < iter.first) {
                        isFind = false;
                        break;
                    }
                }
            }
            if (!isFind) continue;

            offset += sizeof(uint16_t);
            uint16_t realCount;
            memcpy(&realCount, blockData + offset, sizeof(uint16_t));
            offset += sizeof(uint16_t);

            uint32_t refTs;
            memcpy(&refTs, blockData + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            for (int i=0; i<realCount; i++) {
                uint16_t deltaTs;
                memcpy(&deltaTs, blockData + offset, sizeof(uint16_t));
                offset += sizeof(uint16_t);

                float v;
                memcpy(&v, blockData + offset, sizeof(float));
                offset += sizeof(float);

                uint32_t timestamp = refTs + deltaTs;
                if (timestamp >= begin && timestamp <= end) {
                    if (res2values.find(iter.second) == res2values.end()) {
                        res2values[iter.second] = std::vector<SpotValue>();
                    }
                    SpotValue sp;
                    sp.resource_id = iter.second;
                    sp.timestamp = timestamp;
                    sp.value =  fmt::format("{:.8G}", v);
                    res2values[iter.second].push_back(sp);
                }
            }
        }
//        while (true) {
//            if (offset >= dataLen) {
//                break;
//            }
//
//            uint16_t id;
//            memcpy(&id, blockData + offset, sizeof(uint16_t));
//            if (resMap.count(id) == 0) {
//                offset += spotUnitSize * spotUnitCount + sizeof(uint32_t) + sizeof(uint16_t)*2;
//                continue;
//            }
//            offset += sizeof(uint16_t);
//
//            uint16_t realCount;
//            memcpy(&realCount, blockData + offset, sizeof(uint16_t));
//            offset += sizeof(uint16_t);
//
//            uint32_t refTs;
//            memcpy(&refTs, blockData + offset, sizeof(uint32_t));
//            offset += sizeof(uint32_t);
//
//            for (int i=0; i<realCount; i++) {
//                uint16_t deltaTs;
//                memcpy(&deltaTs, blockData + offset, sizeof(uint16_t));
//                offset += sizeof(uint16_t);
//
//                float v;
//                memcpy(&v, blockData + offset, sizeof(float));
//                offset += sizeof(float);
//
//                uint32_t timestamp = refTs + deltaTs;
//                if (timestamp >= begin && timestamp <= end) {
//                    if (res2values.find(resMap[id]) == res2values.end()) {
//                        res2values[resMap[id]] = std::vector<SpotValue>();
//                    }
//                    SpotValue sp;
//                    sp.resource_id = resMap[id];
//                    sp.timestamp = timestamp;
//                    sp.value = std::to_string(v);
//                    res2values[resMap[id]].push_back(sp);
//                }
//            }
//            if (realCount < spotUnitCount) {
//                offset += spotUnitSize * (spotUnitCount - realCount);
//            }
//        }
    };
    //读取文件进行查找
    for (auto file : files) {
        std::string pathIdx = mainDir_ + "/" + file + ".idx";
        std::string pathDat = mainDir_ + "/" + file + ".dat";
        if (access(pathIdx.c_str(), F_OK) != 0 || access(pathDat.c_str(), F_OK) != 0) {
            continue;
        }

        //读取index
        int tmpHandle = open(pathIdx.c_str(), O_LARGEFILE | O_NOATIME | O_RDONLY, 0);
        if (tmpHandle < 0) continue;

        struct stat statbuf;
        if (fstat(tmpHandle, &statbuf) < 0) continue;

        int fileSize = statbuf.st_size;

        char *buff = new char[fileSize];
        read(tmpHandle, buff, fileSize);
        close(tmpHandle);

        tmpHandle = open(pathDat.c_str(), O_LARGEFILE | O_NOATIME | O_RDONLY, 0);
        if (tmpHandle < 0) {
            delete []buff;
            continue;
        }

        BlockInfo* blockInfo;
        uint32_t idx_offset = 0;//
        int64_t dat_begin = -1;
        uint32_t dat_end = 0;
        std::list<BlockInfo*> bList;

        auto ReadData = [&] () {
            lseek(tmpHandle, dat_begin, SEEK_SET);
            char *dataBuff = new char[dat_end - dat_begin];
            read(tmpHandle, dataBuff, dat_end - dat_begin);
            uint64_t dat_offset = 0;

            for (auto &bInfo : bList) {
                //校验块数据crc
                auto crc = CheckCRC((unsigned char*)(dataBuff + dat_offset), bInfo->dataLen);
                if (crc != bInfo->crc) {
                    dat_offset += bInfo->dataLen;
                    continue;
                }

                if (bInfo->compressType == CompressType::Identity) {
                    ParseData(dataBuff + dat_offset, bInfo->dataLen, bInfo->spotUnitCount, bInfo->maxSportId);
                } else {
                    //解压
                    size_t decompress_size_needed = ZSTD_getDecompressedSize(dataBuff + dat_offset, bInfo->dataLen);
                    char *decompressBuff = new char[decompress_size_needed];
                    memset(decompressBuff, 0, decompress_size_needed);
                    size_t dstSize = ZSTD_decompress((void *) decompressBuff, decompress_size_needed, dataBuff + dat_offset, bInfo->dataLen);
                    if (!ZSTD_isError(dstSize)) {
                        ParseData(decompressBuff, dstSize, bInfo->spotUnitCount, bInfo->maxSportId);
                    } else {
                        Errorf("ZSTD_decompress error, aborted");
                    }
                    delete []decompressBuff;
                }
                dat_offset += bInfo->dataLen;
            }
            delete []dataBuff;
        };

        while (idx_offset + sizeof(BlockInfo) <= fileSize) {
            blockInfo = (BlockInfo*)(buff+idx_offset);
            idx_offset += sizeof(BlockInfo);
            if (blockInfo->startTs > end || blockInfo->endTs < begin) {
                dat_end += blockInfo->dataLen;
                continue;
            }
            if (dat_begin < 0) dat_begin = dat_end;
            dat_end += blockInfo->dataLen;

            bList.push_back(blockInfo);
            if (dat_end - dat_begin > 65536) {// 大于64k 读取一次
                ReadData();
                bList.clear();
                dat_begin = -1;
            }
        }

        //读取剩余部分数据
        if (dat_begin > 0) {
            ReadData();
        }
        delete []buff;
        close(tmpHandle);
    }

    //从内存中读取数据
    std::lock_guard<std::mutex> lock(dataMutex_);
    for (auto &iter : resMap) {
        if (idToDatasMap_.count(iter.first) > 0) {
            for (auto &spotUnit : idToDatasMap_[iter.first]) {
                if (spotUnit.timestamp >= begin && spotUnit.timestamp <= end) {
                    SpotValue sp;
                    sp.resource_id = iter.second;
                    sp.timestamp = spotUnit.timestamp;
                    sp.value = fmt::format("{:.8G}", spotUnit.value);
                    res2values[iter.second].push_back(sp);
                }
            }
        }
    }
    return SUCCESS_X;
}

int TsdbEngineFile::Insert(const std::vector<SpotValue> &spotValues) {
    if (spotValues.empty()) return SUCCESS_X;

    std::lock_guard<std::mutex> lock(dataMutex_);
    for (auto &value : spotValues) {
        int spot_id = FindIdByResourceId(value.resource_id, true);//获取对应的int id
        SpotUnit v;
        v.value = atof(value.value.c_str());
        v.timestamp = value.timestamp;
        idToDatasMap_[spot_id].push_back(v);
    }
    return SUCCESS_X;
}

int TsdbEngineFile::UpdateTsdbConfig(const StorageDynamicConf *dynamicConf) {
    //更新存储最长天数
    maxPersistenceTime_ = dynamicConf->maxPersistenceTime;
    return SUCCESS_X;
}

void TsdbEngineFile::SaveToFileLoop() {
    uint64_t lastWriteDataToFileTime = 0;
    uint64_t lastDeleteFilesOutdate = 0;
    uint64_t lastWriteSpotIdToFile = 0;

    uint64_t tCount = 0;
    while (loopRun_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        tCount += 100;
        //判断是否有新加测点需要落盘
        if (isAddSpot_ && tCount - lastWriteSpotIdToFile > 60000) {
            WriteSpotIdToFile();
            lastWriteSpotIdToFile = tCount;
        }

        //判断数据是否达到阈值然后落盘
        if (tCount - lastWriteDataToFileTime > 60000) {
            WriteDataToFile();
            lastWriteDataToFileTime = tCount;
        }

        //删除过期文件
        if (tCount - lastDeleteFilesOutdate > 300000) {
            DeleteFilesOutdate();
            lastDeleteFilesOutdate = tCount;
        }
    }
    loopRun_ = true;
}

int TsdbEngineFile::FindIdByResourceId(const std::string &resourceId, bool isAdd) {
    std::lock_guard<std::mutex> lock(spotMutex_);
    auto iter = spotMap_.find(resourceId);
    if (iter != spotMap_.end()) {
        return iter->second;
    }
    if (!isAdd) {
        return -1;
    }
    isAddSpot_ = true;
    int id = spotMap_.size() + 1;
    spotMap_[resourceId] = id;
    return id;
}

void TsdbEngineFile::WriteSpotIdToFile() {
    std::string spotStr = "";
    {
        std::lock_guard<std::mutex> lock(spotMutex_);
        for (auto &spot : spotMap_) {
            spotStr += spot.first + "," + std::to_string(spot.second) + "\n";
        }
        isAddSpot_ = false;
    }

    std::string csv_path = mainDir_ + "/spot.csv";
    int flags = O_LARGEFILE | O_NOATIME | O_RDWR | O_CREAT;
    mode_t modes = S_IRUSR | S_IWUSR;
    int tmpHandle = open(csv_path.c_str(), flags, modes);
    if (tmpHandle < 0) {
        Error("WriteSpotIdToFile open file error. {}", csv_path.c_str());
        return;
    }

    write(tmpHandle, spotStr.c_str(), spotStr.size());
    close(tmpHandle);
    return;
}

void TsdbEngineFile::WriteDataToFile() {
    while (true) {
        time_t startTs = 0;
        bool isWrite = false;
        {
            std::lock_guard<std::mutex> lock(dataMutex_);
            for (auto &data : idToDatasMap_) {
                if (data.second.empty()) continue;
                if (data.second.size() > maxSpotMemoryCount_) {
                    isWrite = true;
                }
                if (startTs == 0) {
                    startTs = data.second.front().timestamp;
                }
                if (data.second.front().timestamp < startTs) {
                    startTs = data.second.front().timestamp;
                }
            }
        }
        if (!isWrite) {
            return;
        }

        //根据起始时间计算年月日
        struct tm tm = *localtime((time_t *) &startTs);
        char dateC[10];
        memset(dateC, 0, 10);
        strftime(dateC, 29, "%Y%m%d", &tm);

        //将测点数据置换出来
        std::map<uint16_t, std::list<SpotUnit>> dataMap;
        int maxSportId = spotMap_.size();
        for (uint16_t i=1; i <= maxSportId; i++) {
            std::lock_guard<std::mutex> lock(dataMutex_);
            if (idToDatasMap_.find(i) == idToDatasMap_.end() || idToDatasMap_[i].size() == 0) {
                continue;
            }
            int iCount = 0;
            while (!idToDatasMap_[i].empty()) {
                time_t ts = (time_t)idToDatasMap_[i].front().timestamp;
                struct tm tm1 = *localtime((time_t *) &ts);
                if (tm.tm_year != tm1.tm_year || tm.tm_mon != tm1.tm_mon || tm.tm_mday != tm1.tm_mday) {
                    break;
                }

                dataMap[i].splice(dataMap[i].end(), idToDatasMap_[i], idToDatasMap_[i].begin());
                iCount++;
                if (iCount == maxSpotMemoryCount_) {
                    break;
                }
            }
        }

        //计算所需内存空间,并申请内存空间
        int spotUnitSize = sizeof(float) + sizeof(uint16_t);
        size_t blockSize = dataMap.size() * (spotUnitSize * maxSpotMemoryCount_ + sizeof(uint32_t) + sizeof(uint16_t)*2) + 1;

        if (blockBuffSize_ < blockSize) {
            if (blockBuff_ != nullptr) {
                delete []blockBuff_;
                blockBuff_ = nullptr;
            }
            blockBuff_ = new(std::nothrow)char[blockSize];
            if (blockBuff_ == nullptr) {
                Errorf("WriteDataToFile new blockBuff error size:%d", blockSize);
                return;
            }
            blockBuffSize_ = blockSize;
        }

        //块信息
        memset(blockBuff_, 0, blockBuffSize_);
        BlockInfo blockInfo;
        blockInfo.compressType = compressType_;
        blockInfo.startTs = startTs;
        blockInfo.endTs = startTs;
        blockInfo.maxSportId = maxSportId;
        blockInfo.spotUnitCount = maxSpotMemoryCount_;

        int offset = 0;
        //组块数据
        for (auto &data : dataMap) {
            memcpy(blockBuff_ + offset, &data.first, sizeof(uint16_t));
            offset += sizeof(uint16_t);

            uint16_t realCount = data.second.size();
            memcpy(blockBuff_ + offset, &realCount, sizeof(uint16_t));
            offset += sizeof(uint16_t);

            startTs = data.second.front().timestamp;
            memcpy(blockBuff_ + offset, &startTs, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            uint16_t deltaTs;
            for (auto &spotUnit : data.second) {
                deltaTs = spotUnit.timestamp - startTs;
                memcpy(blockBuff_ + offset, &deltaTs, sizeof(uint16_t));
                offset += sizeof(uint16_t);

                memcpy(blockBuff_ + offset, &spotUnit.value, sizeof(float));
                offset += sizeof(float);

                if (spotUnit.timestamp > blockInfo.endTs) {
                    blockInfo.endTs = spotUnit.timestamp;
                }
            }
            int emptyNum = maxSpotMemoryCount_ - realCount;
            offset += emptyNum * spotUnitSize;
        }

        std::string dataFileName = mainDir_ + "/" + dateC + ".dat";

        int flags = O_LARGEFILE | O_NOATIME | O_RDWR | O_CREAT | O_APPEND;
        mode_t modes = S_IRUSR | S_IWUSR;

        int tmpHandle = open(dataFileName.c_str(), flags, modes);
        if (tmpHandle < 0) {
            Error("Open file error. {}", dataFileName.c_str());
            continue;
        }

        if (compressType_ == CompressType::Zstd) {
            ZSTD_compressBound(blockSize);
            int tempSize = blockSize / 3;
            if (compressBuffSize_ < tempSize) {
                if (compressBuff_ != nullptr) {
                    delete[]compressBuff_;
                    compressBuff_ = nullptr;
                }
                compressBuff_ = new(std::nothrow)char[tempSize];
                compressBuffSize_ = tempSize;
            }
            memset(compressBuff_, 0, compressBuffSize_);
            size_t compressedLen = ZSTD_compress((void *)compressBuff_, compressBuffSize_, (void *) blockBuff_, offset, 1);
            if (ZSTD_isError(compressedLen)) {
                Errorf("ZSTD_compress error, abort");
                close(tmpHandle);
                continue;
            }
            blockInfo.dataLen = compressedLen;
            blockInfo.crc = CheckCRC((unsigned char *)compressBuff_, compressedLen);
            write(tmpHandle, compressBuff_, compressedLen);
        } else {
            blockInfo.dataLen = offset;
            blockInfo.crc = CheckCRC((unsigned char *)blockBuff_, offset);
            write(tmpHandle, blockBuff_, offset);
        }
        close(tmpHandle);

        //写入索引数据
        std::string indexFileName = mainDir_ + "/" + dateC + ".idx";
        tmpHandle = open(indexFileName.c_str(), flags, modes);
        if (tmpHandle < 0) {
            Error("Open file error. {}", indexFileName.c_str());
            continue;
        }

        write(tmpHandle, &blockInfo, sizeof(blockInfo));
        close(tmpHandle);
    }
}

unsigned short int TsdbEngineFile::CheckCRC(unsigned char *array, int length) {
    unsigned short int crc_ta[16] = {
            0x0000,0x1021,0x2042,0x3063,0x4084,0x50a5,0x60c6,0x70e7,
            0x8108,0x9129,0xa14a,0xb16b,0xc18c,0xd1ad,0xe1ce,0xf1ef
    };
    unsigned short int crc;
    unsigned char da;
    crc = 0;
    while (length-- != 0) {
        da = ((unsigned char)(crc / 256)) / 16;
        crc <<= 4;
        crc ^= crc_ta[da ^ (*array / 16)];
        da = ((unsigned char)(crc / 256)) / 16;
        crc <<= 4;
        crc ^= crc_ta[da ^ (*array & 0x0f)];
        array++;
    }
    return crc;
}

bool TsdbEngineFile::ScanDir(uint64_t begin, uint64_t end, std::vector<std::string> &files) {
    struct stat s;
    lstat(mainDir_.c_str(),&s);
    if(!S_ISDIR(s.st_mode)){
        SPDLOG_ERROR("Path is not dir, path={0}", mainDir_.c_str());
        return false;
    }

    auto getIntTime = [] (time_t ts) {
        struct tm tm = *localtime((time_t *) &ts);
        char dateC[10];
        memset(dateC, 0, 10);
        strftime(dateC, 29, "%Y%m%d", &tm);
        return atol(dateC);
    };

    uint64_t start_date = getIntTime(begin);
    uint64_t end_date = getIntTime(end);

    struct dirent *filename;
    DIR *dir;
    dir=opendir(mainDir_.c_str());
    if(NULL==dir){
        SPDLOG_ERROR("Path open fail, path={0}", mainDir_.c_str());
        return false;
    }

    std::vector <std::string> file_paths;
    while((filename=readdir(dir))!=NULL){
        if(strcmp(filename->d_name,".")==0 || strcmp(filename->d_name,"..")==0){
            continue;
        }
        std::string namestr = filename->d_name;
        auto pos = namestr.find(".idx");
        if (pos == std::string::npos) {
            continue;
        }
        namestr = namestr.substr(0, pos);
        auto date = atol(namestr.c_str());

        if (begin < 0) {
            files.push_back(namestr);
        } else if (date >= start_date && date <= end_date) {
            files.push_back(namestr);
        }
    }
    closedir(dir);
    std::sort(files.begin(), files.end());
    return true;
}

void TsdbEngineFile::DeleteFilesOutdate() {
    //计算两个日期的间隔天数
    auto DateDiff = [] (std::string date)
    {
        if (date.size() < 8) {
            return -1;
        }
        int year1, month1, day1;
        year1 = atoi(date.substr(0, 4).c_str());
        month1 = atoi(date.substr(4, 2).c_str());
        day1 = atoi(date.substr(6, 2).c_str());
        if (month1 > 12 || day1 > 31)
            return -1;

        int year2, month2, day2;
        time_t t=time(NULL);
        struct tm tm = *localtime((time_t *) &t);
        year2 = 1900 + tm.tm_year;
        month2 = tm.tm_mon + 1;
        day2 = tm.tm_mday;

        int delta = 0;
        //date1比date2少时，date1日期加1
        while(true)
        {
            if (year1 > year2 || (year1 == year2 && month1 > month2) ||
                (year1 == year2 && month1 == month2 && day1 > day2))
            {
                delta = -1;
                break;
            }
            if (year1 == year2 && month1 == month2 && day1 == day2) break;

            day1++;
            int lastDay;
            switch(month1)
            {
                case 1:
                case 3:
                case 5:
                case 7:
                case 8:
                case 10:
                case 12:
                    lastDay=31;
                    break;
                case 2:
                    lastDay = 28+((year1%4==0) && (year1%100!=0)||year1%400==0);
                    break;
                default:
                    lastDay = 30;
            }
            if(day1 > lastDay)
            {
                day1 = 1;
                month1++;
                if(month1 > 12)
                {
                    month1 = 1;
                    year1++;
                }
            }
            delta++;
        }
        return delta;
    };

    std::vector<std::string> files;
    ScanDir(-1, -1, files);
    for (auto &file : files) {
        int d = DateDiff(file);
        if (d >= maxPersistenceTime_ || d < 0) {
            std::string str = mainDir_ + "/" + file + ".idx";
            remove(str.c_str());
            str = mainDir_ + "/" + file + ".dat";
            remove(str.c_str());
            SPDLOG_ERROR("Remove history file:{}", file);
        }
    }
}
}  // namespace xboard
}  // namespace xbrother
