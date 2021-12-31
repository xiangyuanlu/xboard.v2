#pragma once
#include "../command.h"

class Collect
{
public:
    /**
    数据采集：实现数据采集
    @param  [in] board 板卡信息
    @return  成功SUCCESS_X 失败 参考 lib/types/error_code.h
    @remark  备注
    */
    virtual int Run();

    /**
    下发控制：实现修改设备控制测点值到

    @param  [in] board 板卡信息
    @param  [in] value 设置的值，由用户输入
    @return  成功SUCCESS_X 失败 参考 lib/types/error_code.h
    @remark  备注
    */
    virtual int Control();
};
