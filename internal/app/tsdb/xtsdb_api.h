#pragma once
#include "xtsdb_define.h"

/*------------------------------------------------API-----------------------------------------------------*/
void XtsdbInit(const string &confFile);//初始化xtsdb, cofPath:配置参数文件存储路径
bool XtsdbSetConfig(const TConfigParam &param);//更新配置
void XtsdbGetConfig(TConfigParam &param);//获取配置
bool XtsdbAddData(const std::list<TDataUnit> &datas); //添加数据
bool XtsdbGetData(const TWebParam &param, std::vector<TDataUnit> &datas);//获取数据
