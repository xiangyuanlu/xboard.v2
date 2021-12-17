#pragma once

#include <vector>

#include "board_info.h"
#include "platform.h"

#ifdef __cplusplus
extern "C"
{
#endif
    // agent 需要实现的接口
    /******************************************************************************/
    // 初使化采集驱动，加载动态库时会调用一次
    int InitDrv(IPlatform *pl);

    // 释放驱动，在卸载动态库前调用一次
    int FreeDrv();

    /*************************************************************************/
    int AddBoard(BoardInfo &boardInfo);
    int UpdateBoard(BoardInfo &boardInfo);
    int DeleteBoard(std::string board_id);

    // 调用方遍历调用
    int UpdateTemplate(std::string board_type);

    int GetConfigUI(std::string &params);
    // int RefreshResource(std::string board_id)

    // 实时测点，支持获取一批测点的实时采集值
    int GetValue(std::vector<std::string> &ids, std::vector<SpotValue> &values);

    // 设置测点值
    int Control(SpotValue &value);

    // 告警设置，对于下层支持告警的确认，受理才需要此接口,GUID\确认或受理，平台定义通用json格式
    // int SetAlarm(std::string json) TODO

    int StartBoardCollect(std::vector<std::string> board_ids);

    int StopBoardCollect(std::vector<std::string> board_ids);

    // 参数是动态库与前端约定
    int AdvanceOperater(std::string board_id, std::string json);

    /**************************************调试辅助接口********************************/
    int TestConnection(std::string board_id);

    // 一组接口实现
    int DebugConnection(std::string board_id);

    // int GetProtocol(std::vector<std::string>& protocols);

    int CapturePacket(std::string board_id);

    // 一组接口实现
    int DebugTemplate(std::string template_id);

    // 自监控信息
    int Debug(std::string url, std::string &result);

// 修改下层资源信息 TODO
// int SetResource(std::string json)
#ifdef __cplusplus
}
#endif
