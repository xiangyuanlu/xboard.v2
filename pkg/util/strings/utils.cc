/*
 * @Description: 公共库实现
 * @Author: your name
 * @LastEditors: Please set LastEditors
 * @Date: 2019-05-15 14:58:25
 * @LastEditTime: 2019-05-15 17:23:30
 */

#include "transfer/utils.h"

BEGIN_TRANSFER_NAMESPACE
/**
 * @description: 把字符参数分隔成map
 * @param ：传入的字符串，格式为aaa:bb;ccc:dd
 * @return: k,v映射
 */
StrStrMap SplitParams(const char* params) {
    StrStrMap ret;
    std::string s(params);
    std::string delim(";");

    size_t start = 0;
    size_t end = s.find(delim);
    while (end != std::string::npos) {
        std::string sub = s.substr(start, end - start);
         ret.insert(SplitString(sub));
        start = end + 1;
        end = s.find(delim, start);
    }
    // 处理最后一个
    ret.insert(SplitString(s.substr(start)));

    return ret;
}

// 根据string分隔成pair
StrStrMapValue SplitString(const std::string &str) {
    size_t pos = str.find("=");
    if (pos == std::string::npos) {
        return StrStrMap::value_type("", "");  // 返回空值，由应用层判断
    }
    return StrStrMapValue(str.substr(0, pos), str.substr(pos + 1));
}

END_TRANSFER_NAMESPACE
