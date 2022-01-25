#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"

#ifdef __cplusplus
extern "C"
{
#endif

	//初始化采集驱动，加载动态库会调用一次
	//--IPlateform平台提供回调接口
	int InitDrv(ISouthPlatform *pl) {
		return 0;
	}

	//释放驱动，在卸载动态库前调用一次，施放所有对象和线程资源
	int FreeDrv() {
		return 0;
	}

	//添加设备完成后，自动启动采集
	//--boardInfo设备配置信息
	int AddBoard(const BoardInfo &boardInfo) {
		return 0;
	}

	//更新设备
	//--boardInfo设备配置信息
	int UpdateBoard(const BoardInfo &boardInfo) {
		return 0;
	}

	//删除设备
	//--board_id设备ID
	int DeleteBoard(const std::string &board_id) {
		return 0;
	}

	//web更新驱动点表时，平台调用该接口，通知驱动刷新板卡信息
	//--board_type板卡类型
	int UpdateTemplate(const std::string &board_type) {
		return 0;
	}

	//获取web界面添加设备时所需的通讯参数和协议参数等渲染信息
	//每个动态库支持多种协议，接口只返回请求协议类型的参数
	//--protocol协议类型
	//--params以json格式返回参数信息
	int GetConfigUI(const std::string &protocol, std::string &params) {
		return 0;
	}

	//获取一组测点的实时采集值，实现时务必通过push_back往values写数据
	//--ids一组测点ID
	//values返回的测点值及状态
	int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
		return 0;
	}

	//设置测点值
	//--board_id板卡ID
	//--spot_id测点ID（拼接后的ID，包含board_id）
	//--value测点值
	int Control(const std::string &board_id, const std::string &spot_id,
			const std::variant<int64_t, double, std::string> &value) {
		return 0;
	}

	//告警设置，对于下层支持告警确认，受理需要调用此接口
	//int SetAlarm(const std::string &json);

	//启动板卡采集，只修改对象的采集状态
	//--board_ids板卡ID列表
	int StartBoardCollect(const std::vector<std::string> &board_ids) {
		return 0;
	}

	//停止板卡采集，只修改对象的采集状态
	//--board_ids板卡ID列表
	int StopBoardCollect(const std::vector<std::string> &board_ids) {
		return 0;
	}

	//测试连接
	//--board_id板卡ID
	//--error_codes返回list最多2个错误码，第一个是连接操作结果，第二个是收发包结果
	int TestConnection(const std::string &board_id, std::vector<int> &error_codes) {
		return 0;
	}

	//调试连接（需平台实现：前端第一次调用时没有debug_id，平台生成id）
	//--board_id板卡ID
	//--debug_id调试ID
	//--logs日志信息（json格式、调试信息）
	int DebugConnection(const std::string &board_id, const std::string &debug_id, std::string &logs) {
		return 0;
	}

	//高级操作，调试类接口及动态库私有配置接口，调用不频繁，模拟RPC方式实现，比如数据抓包
	//--board_id板卡ID
	//--url新增功能就在此描述接口功能：
	//		capture/status	抓包状态
	//		capture/start	启动抓包
	//		capture/stop	停止抓包
	//--params不同功能不同格式的字符串参数
	//--result不同功能不同格式的字符串返回结果
	int AdvanceRPC(const std::string &board_id, const std::string &url, const std::string &params, std::string &result) {
		return 0;
	}

	//调试驱动（一组接口实现）
	//int DebugTemplate(const std::string &template_id);

	//自监控
	//int Debug(const std::string &url, std::string &result);

	//修改下层配置信息
	//int SetResource(const std::string &json):

#ifdef __cplusplus
}
#endif

