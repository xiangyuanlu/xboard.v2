#pragma once

#include <string>

namespace xbrother {
namespace util {

//文件是否存在
bool FileExist(const std::string &file);

//如果目录不存在则创建,可以创建多级目录或者文件
bool MakePath(const std::string &path);

//如果目录存在则删除
bool RemovePath(const std::string &path);

bool GetSysAvailableMem(uint32_t &availableMem);

}  // namespace util
}  // namespace xbrother
