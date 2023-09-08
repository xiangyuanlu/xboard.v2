#pragma once

#include <map>
#include <string>
#include <vector>
using namespace std;

// process返回值定义
#define RETURN_PASS -1
#define RETURN_NEXT 0
#define RETURE_FINISH 1

#define RULETYPE_ALARM "alarm"
#define RULETYPE_FILTER "filter"
#define RULETYPE_COMPRESS "compress"

#define RULE_OP_ADD "Add"
#define RULE_OP_DEL "Del"
#define RULE_OP_GET "Get"
#define RULE_OP_SET "Set"
#define RULE_OP_ClEAR "CLEAR"
#define RULE_BATCH_ADD "BATCH_ADD"

enum StatusEvenState { ResourceStatus_error = 0, ResourceStatus_recover };
enum ThresholdOperator {
  Gt = 1,  //大于
  Eq,      //等于
  Lt,      //小于
  Ge,      //大于等于
  Le,      //小于等于
  Ne       //不等于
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
  Lost = 0,      // 通信中断
  Normal1 = 1,   // 正常
  Upper = 2,     // 过高告警
  Abnormal = 3,  // 不正常值
  Lower1 = 4,    // 过低告警
  Error = 5,     // 错误数据
  Confirm2 = 6,  // 确认
  Event1 = 7,    // 事件
  // Fault = 8,     // 故障
  Pause = 30,  // 停止采集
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

struct FilterRule {
  bool enable;
  string id;           //规则ID
  string displayName;  //显示名称
  int level;           //等级
  string content;      //操作规则
  float max;           //最大值
  float min;           //最小值
  bool effectMax;      //最大值是否有效
  bool effectMin;      //最小值是否有效
  string filterType;   //过滤类型（次数或时间）
  int threshold;       //次数或时间
  int type;            //告警类型
  string extends;      //拓展
};

struct CompressRule {
  bool enable;
  string id;       //规则ID
  string type;     //类型按变化率或变化大小
  float param;     //百分率
  int interval;    //事件间隔
  string extends;  //拓展
};

struct ThresholdRule {
  bool enable;
  string id;                    //规则ID
  string type;                  //类型
  string displayName;           //名称
  Type alarmType;               //报警类型
  int level;                    //等级
  ThresholdOperator op;         //操作规则
  float alrmvalue;              //阈值
  ThresholdOperator recoverop;  //操作规则
  float recovervalue;           //阈值
  string content;               //操作规则
  int twinkleTime;              //超限时间
  int continuousTime;           //闪烁时间
  string extends;               //拓展
};

struct ChangeRule {
  bool enable;
  string id;           //规则id
  string displayName;  //名称
  int level;           //等级
  int type;            //告警类型
  string content;      //告警描述
  string extends;      //拓展
};

struct AllRule {
  FilterRule filter;      //过滤规则
  CompressRule compress;  //压缩规则
  ThresholdRule value;    //事件生成器规则阈值算法
  ChangeRule change;      //事件生成器规则变化算法
};

struct State {
  Status status;        //确认状态
  int64_t createtime;   //产生时间
  int64_t recovetime;   //恢复时间
  int64_t confrimtime;  //确认时间
  string snapshot;      //触发值
  string description;   //确认描述
  string threshold;     //告警阈值
  string processor;     //处理人
};

struct ResourceInfo {
  string location;             //告警位置(符号)
  string locationDisplayName;  //告警位置(中文)
  string deviceID;             //设备ID
  string name;                 //设备名字
  string monitor;              //监控对象
};

//事件信息
struct EventInfo {
  string guid;                  // guid
  string ruleId;                // 规则id
  string resourceId;            //测点id
  Level level;                  //等级
  Type type;                    //类型（表象原因）
  State state;                  //状态
  ResourceInfo resourceInfo;    //测点相关数据
  string description;           //事件描述
  string systemType;            //来源系统
  Category category;            //种类
  SubCategory subCategory;      //子种类
  ProduceReason produceReason;  //产生根本原因
  string suggest;               //建议，关联知识库
  string labels;                //标签
  string number;                //统计编号
  string extends;               //额外
};

//规则文件
struct JSPlan {
  string name;
  string displayName;
  string description;
  int64_t createTime;
  int64_t updateTime;
  int64_t deleteTime;
  bool disable;
  bool readonly;
  int priority;
};

struct JSRule {
  string id;
  string type;
  string payload;
  string name;
  string description;
  int64_t createTime;
  int64_t updateTime;
  int64_t deleteTime;
  string option;
  string sources;
  string reserved;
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
  string displayName;
  string description;
  vector<JSRule> rules;
  JSCompressor compressor;
};

struct SrtRule {
  string strFilter;
  string strCompress;
  string strAlarm;
};