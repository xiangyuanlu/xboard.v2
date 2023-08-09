
#pragma once
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "file/b_file_csv.h"

namespace xbrother {
namespace xboard {
class HEEPEventData : public BaseData {
 public:
  std::string SerialNo;
  std::string ID;
  std::string NMAlarmID;
  std::string AlarmTime;
  std::string AlarmLevel;
  std::string AlarmFlag;
  std::string AlarmDesc;
  std::string EventValue;
  std::string SignalNumber;
  std::string AlarmRemark;
};

class HEEPHistoryData : public BaseData {
 public:
  std::string Time;
  std::string SingalID;
  std::string SingalNumber;
  std::string SignalDesc;
  std::string SignalType;
  std::string Value;
};

struct CSVFileConf {
  int fileIndex;              //当前文件索引
  size_t curSize;             //当前文件+缓存大小
  size_t totalSize;           //当前文件+缓存大小
  int insertIndex;            //但前插入索引
  std::string filePath;       //文件基础路径
  std::string curFile;        //当前文件名
  std::ostringstream buffer;  //缓存数据
};

struct SaveFileConf {
  int interval;          //存储价格时间(次数)
  int saveSize;          //按字节大小落盘
  int splitSize;         //按字节代大小分割文件
  int expire;            //过期时间(小时)
  std::string basePath;  //存文件的基础路径
};

}  // namespace xboard
}  // namespace xbrother