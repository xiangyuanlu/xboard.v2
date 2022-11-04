#pragma once

#include <map>
#include <string>
#include <vector>
using namespace std;

// process返回值定义
#define RETURN_PASS -1
#define RETURN_NEXT 0

enum StatusEvenState { ResourceStatus_error = 0, ResourceStatus_recover };

struct FilterRule {
  bool enable;
  string name;         //规则ID
  string displayName;  //显示名称
  int level;           //等级
  string content;      //操作规则
  float max;             //最大值
  float min;             //最小值
  bool effectMax;      //最大值是否有效
  bool effectMin;      //最小值是否有效
  string fliterType;   //过滤类型（次数或时间）
  int threshold;       //次数或时间
};

struct CompressRule {
  bool enable;
  string id;     //规则ID
  string type;   //类型按变化率或变化大小
  float param;   //百分率
  int interval;  //事件间隔
};

struct VauleRlue {
  bool enable;
  string name;         //规则ID
  string type;         //类型
  string displayName;  //名称
  string alarmType;    //报警类型
  int level;           //等级
  string op;           //操作规则
  float alrmvalue;     //阈值
  string recoverop;    //操作规则
  float recovervalue;  //阈值
  string content;      //操作规则
  int twinkleTime;     //超限时间
  int continuousTime;  //闪烁时间
  string suggestion;   //建议
  string label;        // label
  bool onoff;          //开关
};

struct ChangeRule {
  bool enable;
  string name;         //规则id
  string displayName;  //名称
  int level;           //等级
  string content;      //温度过高报警
};

struct AllRule {
  FilterRule filter;      //过滤规则
  CompressRule compress;  //压缩规则
  VauleRlue value;        //事件生成器规则阈值算法
  ChangeRule change;      //事件生成器规则变化算法
};

enum Level {
  Mask = 0,
  Emergency = 1,  //紧急
  Critical = 2,   //严重
  Major = 3,      //重要
  Minor = 4,      //次要
  Early = 5       //预警
};

enum Category {
  CategoryUnknown = 0,  //未知
  Alarm = 1,            //告警
  Message = 2           //消息
};

enum SubCategory {
  SubcategoryUnknown = 0,  //未知
  RecoverableAlarm = 100,  //可恢复告警
  BrokenAlarm = 101        //无法恢复告警
};

enum Type {
  Lost = 0,      // 通讯中断（系统）
  Pause = 30,    // 停止采集（系统）
  Upper = 2,     // 过高报警
  Abnormal = 3,  // 不正常值
  Lower1 = 4,    // 过低报警
  Error = 5,     // 错误数据
  Fault = 21,    // 故障
  Default = 255  // 无条件不存储
};

//屏蔽原因与确认原因平级
enum ProduceReason {
  ProduceReasonUnknown = 0,  //未知
  Failure = 1,               //损坏
  Change = 2,                //变更
  Real = 3,                  //其他真实
  Test = 4,                  //测试
  Careless = 5               //误触发
};

enum Status {
  StatusUnknown = 0,  //未知
  Born = 1,           //产生
  Recover = 2,        //恢复
  Accept = 3,         //受理
  Confirm1 = 4,       //确认
  Masked = 5,         //屏蔽
  Cep = 6,            //复杂收敛
  AssignedOrder = 7,  //派单
  CancelOrder = 8     //撤销派单
};

enum Process {
  UnProcess = 0,   //未处理
  Processing = 1,  //处理中
  Assigned = 2,    //已派单
  Processed = 3    //已处理
};

struct State {
  Status status;      //状态
  int64_t timestamp;  //时间戳 单位ms
  string source;  //来源(代码处理) 处理者 或者 产生状态的模块/产生状态的规则id
  string source_display_name;   //来源(用于展示)
  string snapshot;              //触发值
  string description;           //描述
  map<string, string> extends;  //状态额外属性
};

struct ResourceInfo {
  string location;               //告警位置(符号)
  string location_display_name;  //告警位置(中文)
  string device_type;            //设备类型
  string name;                   //告警对象(中文)
  map<string, string> extends;   //资源额外属性
};

//事件信息
struct EventInfo {
  string guid;                   // guid
  string rule_id;                // 规则id
  string resource_id;            //测点id
  vector<State> round_cycle;     //状态流转列表（本轮状态）
  vector<State> life_cycle;      //状态流转列表（完整状态）
  string system_type;            //来源系统
  Level level;                   //等级
  Type type;                     //类型（表象原因）
  Category category;             //种类
  SubCategory sub_category;      //子种类
  ProduceReason produce_reason;  //产生根本原因
  string suggest;                //建议，关联知识库
  string labels;                 //标签
  ResourceInfo resource_info;    //测点相关数据
  string
      processor;  //增加类似处理者字段，以供南北向路由，表示哪个节点处理后续生命周期
  map<string, string> extends;  //事件额外属性
};

//规则文件
struct JSPlan {
  string name;
  string display_name;
  string description;
  int64_t create_time;
  int64_t update_time;
  int64_t delete_time;
  bool disable;
  bool readonly;
  int priority;
  std::map<string, string> filter;
};

struct JSRule {
  string name;
  string type;
  string payload;
  string display_name;
  string description;
  int64_t create_time;
  int64_t update_time;
  int64_t delete_time;
};

struct JSCompressor {
  bool enable;
  string mode;
  float value;
  int interval;
  string payload;
};

struct JSGroup {
  string parent;
  string name;
  string display_name;
  string description;
  vector<JSRule> rules;
  JSCompressor compressor;
};
