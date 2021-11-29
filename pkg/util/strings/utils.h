/*
 * @Description: transfer中用到的公共函数，TODO 抽到公共库中
 * @Author: your name
 * @LastEditors: Please set LastEditors
 * @Date: 2019-05-15 14:56:58
 * @LastEditTime: 2019-05-15 17:19:01
 */

#ifndef TRANSFER_UTILS_H_
#define TRANSFER_UTILS_H_

#include <map>
#include <string>

#include "transfer/macro.h"

BEGIN_TRANSFER_NAMESPACE

typedef std::map<std::string, std::string> StrStrMap;
typedef StrStrMap::value_type StrStrMapValue;

/**
 * @description: 把字符参数分隔成map
 * @param ：传入的字符串，格式为aaa=bb;ccc=dd
 * @return: StrStrMap类型，
 */
StrStrMap SplitParams(const char* params);

/**
 * @description: 根据string分隔成std::pair
 * @param {str}: 字符中格式：aaa=bb 
 * @return: ("aaa", "bb"),如果格式不对，则返回("","")
 */
StrStrMapValue SplitString(const std::string &str);

END_TRANSFER_NAMESPACE

#endif  // TRANSFER_UTILS_H_
