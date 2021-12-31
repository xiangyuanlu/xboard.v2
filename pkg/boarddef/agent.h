#pragma once

#include <list>
#include <variant>
#include <vector>

#include "board_info.h"
#include "platform.h"

//抓包状态，0停止抓包，1启动抓包
enum CaptureStatus : unsigned char {
	CAPTURE_STATUS_STOP,
	CAPTURE_STATUS_START
}

#ifdef __cplusplus
extern "C"
{
#endif
  // agent 需要实现的接口
  /******************************************************************************/
  /**
   * @brief 初使化采集驱动，加载动态库时会调用一次
   *
   * @param pl Platform 平台提供回调接口
   * @return int
   */
  int InitDrv(IPlatform *pl);

  /**
   * @brief 释放驱动，在卸载动态库前调用一次, 释放所有对象和线程资源
   *
   * @return int
   */
  int FreeDrv();

  /*************************************************************************/
  /**
   * @brief 添加完成后，自动启动采集
   *
   * @param board_info 参见结构体
   * @return int 成功返回SUCCESS_X，失败返回其他具体错误码
   */
  int AddBoard(const BoardInfo &board_info);

  /**
   * @param board_info 参见结构体
   * @return int 成功返回SUCCESS_X，失败返回其他具体错误码
   */
  int UpdateBoard(const BoardInfo &board_info);

  /**
   * @param board_id
   * @return int 成功返回SUCCESS_X，失败返回其他具体错误码
   */
	int DeleteBoard(const std::string &board_id);

  /**
   * @brief web更新驱动点表时，平台调用该接口，通知驱动刷新板卡信息
   *
   * @param board_type 板卡类型
   * @return int
   */
	int UpdateTemplate(const std::string &board_type);

  /**
   * @brief 获取界面添加设备时所需通讯参数和协议参数等渲染信息(第一阶段不实行，因为前端也要修改)
   * 每个动态库支持多种协议，接口只返回请求协议类型的参数
   * @param in protocol 协议类型
   * @param out params json格式的参数信息
   * @return int
   */
	int GetConfigUI(const std::string &protocol, std::string &params);

  /**
   * @brief 实时测点，支持获取一批测点的实时采集值
   *
   * @param in ids 请求的测点id，设备也是一个测点
   * @param out values 返回的测点值和状态，仅可以通过push_back 将数据推进去
   * @return int
   */
  int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values);

  /**
   * @brief 设置测点值
   *
   * @param board_id 板卡id
   * @param spot_id  测点id（拼接后的id，包含board_id）
   * @param value 测点值
   * @return int
   */
  int Control(const std::string &board_id, const std::string &spot_id,
              const std::variant<int64_t, double, std::string> &value);

  // 告警设置，对于下层支持告警的确认，受理才需要此接口,GUID\确认或受理，平台定义通用json格式
  // int SetAlarm(std::string json) TODO

  /**
   * @brief 启动板卡采集，只修改对象的采集状态
   *
   * @param board_ids 板卡id
   * @return int
   */
  int StartCollect(const std::vector<std::string> &board_ids);

  /**
   * @brief 停止板卡采集，只修改对象的采集状态
   *
   * @param board_ids 板卡id
   * @return int
   */
  int StopCollect(const std::vector<std::string> &board_ids);

  /**************************************调试辅助接口********************************/

  /**
   * @brief 测试连接
   *
   * @param board_id 板卡id
   * @param error_codes list返回最多两个错误码，第一个是连接操作结果，第二个是收发包结果
   *
   * @return int 结果：SUCCESS_X 操作成功， 其他：操作失败
   */
  int TestConnection(const std::string &board_id, std::vector<int> &error_codes);

  /**
   * @brief 调试连接(平台实现：前端第一次调用时没有debug_id，平台生成id）
   *
   * @param board_id 板卡id
   * @param debug_id 调试id
   * @param logs log日志信息 json 调试信息
   * @return int
   */
  int DebugConnection(const std::string &board_id, const std::string &debug_id, std::string &logs);

  /**
   * @brief 调试类接口以及动态库私有配置接口，需要一组接口，调用不频繁，模拟RPC的方式进行实现，比如数据抓包
   *
   * @param board_id 板卡id
   * @param url 新加功能在此描述接口功能
   *            抓包状态    capture/status
   *            启动抓包    capture/start
   *            停止抓包    capture/stop
   * @param params 不同功能有不同格式字符串参数，参见README
   * @param result 不同功能有不同格式字符串参数，参见README
   * @return int 结果：SUCCESS_X 操作成功， 其他：操作失败
   */
  int AdvancedRPC(const std::string &board_id, const std::string &url, const std::string &params, std::string &result);

  // 一组接口实现
  // int DebugTemplate(std::string template_id); TODO

  // 自监控信息
  // int Debug(std::string url, std::string &result); TODO

// 修改下层资源信息 TODO
// int SetResource(std::string json)
#ifdef __cplusplus
}
#endif