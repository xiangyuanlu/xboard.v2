#pragma once

#include <string>

namespace xbrother {
namespace util {
struct DateTime {
  int year;
  int month;
  int day;
  int hour;
  int minute;
  int second;
};

std::string GetAU02Version();

std::string GetHardwareModel();

std::string GetTFCardPath();

std::string GetMAC(const std::string &iface);

int Reboot();                            //重启
int SynClock(const DateTime &inTime);    //时钟同步
float GetCpuUsageRatio();                //获取CPU使用率
float GetMemoryUsageRatio();             //获取内存使用率
float GetMemoryUsageRatio1();            //获取内存使用率
float GetDiskUsageRatio();               //获取磁盘占用率
std::string GetLocalTime();              //获取本地时间
std::string GetDateFileName();           //获取以日期命名的文件 格式为YYYYMMDD
std::string GetLocalTime(time_t t);      //时间转换
bool IsNewDay(const std::string &date);  //判断十分是新的一天 格式为YYYYMMDD
int GetDaysInMonth(int year, int month);

void GetCpuUsed(long long &idleTime, long long &totalTime);

bool IsDateExpire(int year, int month, int day, int expire);
bool IsDateExpire(const std::string &date, int expire);

time_t String2Timestamp(const std::string &timeStr);

}  // namespace util
}  // namespace xbrother
