#pragma once

namespace xbrother {
namespace util {
//获取系统可用内存，依据free指令 单位为kb,不支持时返回false
bool GetSysAvailableMem(unsigned int &availableMem);
}  // namespace util
}  // namespace xbrother
