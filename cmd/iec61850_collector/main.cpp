#include <signal.h>
#include <unistd.h>
#include <memory>
#include <string>
#include <iostream>
#include <thread>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <ctime>
#include <map>
#include <atomic>
#include <algorithm>
#include <vector>

#include "third_party/cmdline/cmdline.h"
#include "pkg/error/error_code.h"
#include "version.h"

// 先包含log.h，但需要临时取消Error宏以避免与protobuf冲突
#include "pkg/util/log/log.h"

// 保存Error宏定义并取消，避免与protobuf的Error()方法冲突
// protobuf的coded_stream.h中有Error()方法，会被Error宏替换
#ifdef Error
#define LOG_ERROR_MACRO_BACKUP Error
#undef Error
#endif

// 包含IEC61850相关头文件（这些可能会间接包含protobuf头文件）
#include "drivers/iec61850/iec61850_agent.h"
#include "drivers/iec61850/iec61850_board_manager.h"
#include "drivers/iec61850/iec61850_board_builder.h"
#include "drivers/foundation/src/spot_value_manager.h"
#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/spot_value.h"

// 重新定义Error宏（在包含完protobuf头文件后）
#ifdef LOG_ERROR_MACRO_BACKUP
#undef LOG_ERROR_MACRO_BACKUP
#define Error(...)                                                                                      \
  do {                                                                                                  \
    SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::err, __VA_ARGS__); \
  } while (0)
#endif

std::shared_ptr<IEC61850Agent> g_agent = nullptr;
bool g_running = true;
int g_verbose_level = 1;  // 0=minimal, 1=normal, 2=detailed
int g_stats_interval = 60; // 统计信息打印间隔（秒）

// 统计信息
struct ReportStatistics {
  std::atomic<uint64_t> total_reports{0};           // 总上报次数
  std::atomic<uint64_t> total_spots{0};             // 总测点数
  std::atomic<uint64_t> normal_spots{0};            // 正常测点数
  std::atomic<uint64_t> error_spots{0};             // 异常测点数
  std::atomic<uint64_t> last_report_time{0};        // 最后上报时间
  std::map<std::string, uint64_t> spot_update_count; // 每个测点的更新次数
  std::mutex stats_mutex;
};

ReportStatistics g_stats;

// 状态转字符串
std::string StatusToString(XbrotherStatus status) {
  switch (status) {
    case XbrotherStatus::UnKown: return "未知";
    case XbrotherStatus::CommunicationError: return "通信错误";
    case XbrotherStatus::Normal: return "正常";
    case XbrotherStatus::Higher: return "过高";
    case XbrotherStatus::AbnormalValue: return "异常值";
    case XbrotherStatus::Lower: return "过低";
    case XbrotherStatus::ErrorData: return "错误数据";
    case XbrotherStatus::Confirm: return "确认";
    case XbrotherStatus::Event: return "事件";
    case XbrotherStatus::StopCollect: return "停止采集";
    default: return "未知状态(" + std::to_string((int)status) + ")";
  }
}

// 品质转字符串
std::string QualityToString(XbrotherValueQuality quality) {
  switch (quality) {
    case XbrotherValueQuality::Good: return "好值";
    case XbrotherValueQuality::Invaild: return "无效";
    case XbrotherValueQuality::OldData: return "旧值";
    case XbrotherValueQuality::OutOfRange: return "超值域";
    case XbrotherValueQuality::Inconsist: return "不一致";
    case XbrotherValueQuality::Overflow: return "溢出";
    case XbrotherValueQuality::BadReference: return "坏基准值";
    case XbrotherValueQuality::Oscillatory: return "抖动";
    case XbrotherValueQuality::Source: return "源";
    default: return "未知品质(" + std::to_string((int)quality) + ")";
  }
}

// 时间戳转字符串 (秒级时间戳)
std::string TimestampToString(uint64_t timestamp) {
  if (timestamp == 0) return "未设置";
  
  std::time_t t = static_cast<std::time_t>(timestamp);
  std::tm* tm = std::localtime(&t);
  if (tm == nullptr) return "无效时间";
  
  std::ostringstream oss;
  oss << std::put_time(tm, "%Y-%m-%d %H:%M:%S");
  return oss.str();
}

// 时间戳转字符串 (毫秒级时间戳)
std::string TimestampMsToString(uint64_t timestamp_ms) {
  if (timestamp_ms == 0) return "未设置";
  
  uint64_t seconds = timestamp_ms / 1000;
  uint64_t milliseconds = timestamp_ms % 1000;
  
  std::time_t t = static_cast<std::time_t>(seconds);
  std::tm* tm = std::localtime(&t);
  if (tm == nullptr) return "无效时间";
  
  std::ostringstream oss;
  oss << std::put_time(tm, "%Y-%m-%d %H:%M:%S");
  oss << "." << std::setfill('0') << std::setw(3) << milliseconds;
  return oss.str();
}

// 打印统计信息
void PrintStatistics() {
  std::lock_guard<std::mutex> lock(g_stats.stats_mutex);
  
  Info("========== 采集统计信息 ==========");
  Info("总上报次数: {}", g_stats.total_reports.load());
  Info("总测点数: {}", g_stats.total_spots.load());
  Info("正常测点数: {}", g_stats.normal_spots.load());
  Info("异常测点数: {}", g_stats.error_spots.load());
  
  if (g_stats.total_reports > 0) {
    double avg_spots = (double)g_stats.total_spots.load() / g_stats.total_reports.load();
    Info("平均每次上报测点数: {:.2f}", avg_spots);
    
    if (g_stats.total_spots > 0) {
      double normal_rate = (double)g_stats.normal_spots.load() / g_stats.total_spots.load() * 100.0;
      Info("正常率: {:.2f}%", normal_rate);
    }
  }
  
  if (g_stats.last_report_time > 0) {
    Info("最后上报时间: {}", TimestampToString(g_stats.last_report_time));
    uint64_t now = std::time(nullptr);
    if (now > g_stats.last_report_time) {
      Info("距离最后上报: {} 秒", now - g_stats.last_report_time);
    }
  }
  
  // 输出更新最频繁的测点（前10个）
  if (!g_stats.spot_update_count.empty()) {
    Info("更新最频繁的测点 (前10个):");
    std::vector<std::pair<std::string, uint64_t>> sorted_spots(
        g_stats.spot_update_count.begin(), g_stats.spot_update_count.end());
    std::sort(sorted_spots.begin(), sorted_spots.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    
    int count = 0;
    for (const auto& item : sorted_spots) {
      if (count++ >= 10) break;
      Info("  {}: {} 次", item.first, item.second);
    }
  }
  
  Info("===================================");
}

// 测点值回调处理函数 - 增强版
void OnSpotValueChanged(const SpotValue& brdVal, const std::vector<SpotValue>& spots) {
  // 更新统计信息
  {
    std::lock_guard<std::mutex> lock(g_stats.stats_mutex);
    g_stats.total_reports++;
    g_stats.total_spots += spots.size();
    g_stats.last_report_time = std::time(nullptr);
    
    // 统计正常/异常测点数
    uint64_t normal_count = 0;
    uint64_t error_count = 0;
    for (const auto& spot : spots) {
      if (spot.status == XbrotherStatus::Normal) {
        normal_count++;
      } else {
        error_count++;
      }
      // 统计每个测点的更新次数
      g_stats.spot_update_count[spot.resource_id]++;
    }
    g_stats.normal_spots += normal_count;
    g_stats.error_spots += error_count;
  }
  
  // 根据详细程度输出
  if (g_verbose_level == 0) {
    // 最小输出：只输出摘要
    Info("设备[{}] 状态:{} 测点数:{}", 
         brdVal.resource_id, StatusToString(brdVal.status), spots.size());
  } else if (g_verbose_level == 1) {
    // 正常输出：设备信息和测点摘要
    Info("========== 设备上报数据 ==========");
    Info("设备ID: {}", brdVal.resource_id);
    Info("设备状态: {} ({})", StatusToString(brdVal.status), (int)brdVal.status);
    Info("上报时间: {}", TimestampToString(brdVal.timestamp));
    Info("测点数量: {}", spots.size());
    
    // 统计正常/异常数量
    uint64_t normal_count = 0;
    uint64_t error_count = 0;
    for (const auto& spot : spots) {
      if (spot.status == XbrotherStatus::Normal) {
        normal_count++;
      } else {
        error_count++;
      }
    }
    Info("正常测点: {}, 异常测点: {}", normal_count, error_count);
    
    // 只输出异常测点的详细信息
    if (error_count > 0) {
      Info("异常测点详情:");
      for (const auto& spot : spots) {
        if (spot.status != XbrotherStatus::Normal) {
          Info("  [{}] 值:{} 状态:{} 品质:{}", 
               spot.resource_id, spot.value, 
               StatusToString(spot.status), 
               QualityToString((XbrotherValueQuality)spot.quality));
        }
      }
    }
    Info("===================================");
  } else {
    // 详细输出：完整信息
    Info("========== 设备上报数据 ==========");
    Info("设备ID: {}", brdVal.resource_id);
    Info("设备状态: {} ({})", StatusToString(brdVal.status), (int)brdVal.status);
    Info("设备状态值: {}", brdVal.value);
    Info("上报时间: {}", TimestampToString(brdVal.timestamp));
    Info("测点数量: {}", spots.size());
    
    // 输出测点详细信息
    if (!spots.empty()) {
      Info("---------- 测点详细信息 ----------");
      for (size_t i = 0; i < spots.size(); i++) {
        const auto& spot = spots[i];
        
        Info("测点[{}]:", i + 1);
        Info("  资源ID: {}", spot.resource_id);
        if (!spot.standard_id.empty()) {
          Info("  标准化ID: {}", spot.standard_id);
        }
        Info("  测点ID: {}", spot.id);
        Info("  值: {}", spot.value);
        Info("  状态: {} ({})", StatusToString(spot.status), (int)spot.status);
        Info("  品质: {} ({})", QualityToString((XbrotherValueQuality)spot.quality), (int)spot.quality);
        Info("  测点类型: {}", (int)spot.spot_type);
        
        // 时间信息
        if (spot.timestamp > 0) {
          Info("  时间戳(秒): {} ({})", TimestampToString(spot.timestamp), spot.timestamp);
        }
        if (spot.time_ms > 0) {
          Info("  数据时间(毫秒): {} ({})", TimestampMsToString(spot.time_ms), spot.time_ms);
        }
        if (spot.collect_ms > 0) {
          Info("  采集时间(毫秒): {} ({})", TimestampMsToString(spot.collect_ms), spot.collect_ms);
        }
        
        // 延迟计算（如果有数据时间和采集时间）
        if (spot.time_ms > 0 && spot.collect_ms > 0 && spot.collect_ms >= spot.time_ms) {
          uint64_t delay_ms = spot.collect_ms - spot.time_ms;
          Info("  数据延迟: {} ms", delay_ms);
        }
        
        if (spot.reason > 0) {
          Info("  原因码: {}", (int)spot.reason);
        }
        
        Info(""); // 空行分隔
      }
      Info("-----------------------------------");
    }
    
    // 输出统计信息摘要
    {
      std::lock_guard<std::mutex> lock(g_stats.stats_mutex);
      Info("统计信息:");
      Info("  总上报次数: {}", g_stats.total_reports.load());
      Info("  总测点数: {}", g_stats.total_spots.load());
      Info("  正常测点数: {}", g_stats.normal_spots.load());
      Info("  异常测点数: {}", g_stats.error_spots.load());
      if (g_stats.total_reports > 0) {
        double avg_spots = (double)g_stats.total_spots.load() / g_stats.total_reports.load();
        Info("  平均每次上报测点数: {:.2f}", avg_spots);
      }
    }
    
    Info("===================================");
  }
  
  Info(""); // 空行分隔
}

// 信号处理函数
void SignalHandler(int sig) {
  if (sig == SIGTERM || sig == SIGINT) {
    Warn("收到停止信号，正在关闭...");
    g_running = false;
  }
}

// 创建设备信息
BoardInfo CreateBoardInfo(const std::string& resource_id, 
                         const std::string& ip, 
                         const std::string& port,
                         const std::string& instance) {
  BoardInfo info;
  info.resource_id = resource_id;
  info.name = "IEC61850设备_" + resource_id;
  info.board_type = "IEC61850";
  info.is_template_board = false;
  info.limit_interval = 1000;  // 1秒采集间隔
  info.is_collect = true;
  info.driver = "iec61850";
  info.protocol = "IEC61850";
  
  // 协议参数: instance;timezone;localpath
  info.protocol_param = "instance=" + instance + ";timezone=8;localpath=";
  
  // 传输参数: ip1;ip2;port
  info.transfer_param = "ip1=" + ip + ";ip2=;port=" + port;
  
  info.rule = InterruptRule::IRTCommandError;
  info.interrupt_rule_param = "5";  // 连续5次错误后中断
  
  return info;
}

int main(int argc, char *argv[]) {
  // 命令行参数解析
  cmdline::parser p;
  p.add<std::string>("cfg", 'f', "config file path", false, "iec61850_collector.json");
  p.add<std::string>("ip", 'i', "device IP address", true, "");
  p.add<std::string>("port", 'p', "device port", false, "102");
  p.add<std::string>("instance", 'n', "IED instance name", true, "");
  p.add<std::string>("resource_id", 'r', "resource ID", false, "iec61850_device_001");
  p.add<int>("verbose", '\0', "verbose level: 0=minimal, 1=normal, 2=detailed", false, 1);
  p.add<int>("stats-interval", '\0', "statistics print interval (seconds, 0=disable)", false, 60);
  p.add("version", 'v', "show version");
  p.parse_check(argc, argv);
  
  if (p.exist("version")) {
    std::cout << "IEC61850 Collector Version: " << xbrother::xboard::kVersion << std::endl;
    return 0;
  }
  
  // 获取参数
  std::string ip = p.get<std::string>("ip");
  std::string port = p.get<std::string>("port");
  std::string instance = p.get<std::string>("instance");
  std::string resource_id = p.get<std::string>("resource_id");
  g_verbose_level = p.get<int>("verbose");
  g_stats_interval = p.get<int>("stats-interval");
  
  if (ip.empty() || instance.empty()) {
    std::cerr << "错误: 必须指定IP地址(-i)和实例名(-n)" << std::endl;
    return -1;
  }
  
  // 初始化日志
  xbrother::log::getLog().installLog(
    "./logs",           // 日志目录
    "iec61850_collector",  // 运行日志文件名
    "debug",            // 调试日志文件名
    "info",             // 信息日志文件名
    "error",            // 错误日志文件名
    10,                 // 日志文件数量
    10,                 // 日志文件大小(MB)
    "MB",               // 单位
    "info",             // 日志级别
    5,                  // 刷新间隔(秒)
    "iec61850_collector"  // 程序名称
  );
  
  Info("IEC61850独立采集程序启动");
  Info("设备IP: {}, 端口: {}, 实例名: {}, 资源ID: {}", ip, port, instance, resource_id);
  
  // 注册信号处理
  signal(SIGTERM, SignalHandler);
  signal(SIGINT, SignalHandler);
  
  try {
    // 1. 创建设备信息
    BoardInfo boardInfo = CreateBoardInfo(resource_id, ip, port, instance);
    
    // 2. 构建Board对象（Build需要非const引用）
    BoardInfo boardInfoRef = boardInfo;
    std::shared_ptr<Board> board = IEC61850BoardBuilder::Instance().Build(boardInfoRef);
    if (board == nullptr) {
      Error("构建Board对象失败");
      return -1;
    }
    
    // 3. 设置采集状态
    board->status_.StartCollect();
    
    // 4. 创建Agent
    g_agent = std::make_shared<IEC61850Agent>(boardInfo);
    if (g_agent == nullptr) {
      Error("创建IEC61850Agent失败");
      return -1;
    }
    
    // 5. 注册测点值变化回调
    SpotValueManager::Instance().AddSpotChangedHandler(OnSpotValueChanged);
    
    // 6. 添加设备到Agent
    int ret = g_agent->InitAddBoard(board);
    if (ret != SUCCESS_X) {
      Error("添加设备到Agent失败: {}", getErrMsg(ret));
      return -1;
    }
    
    Info("设备添加成功，开始采集...");
    Info("详细程度: {} (0=最小, 1=正常, 2=详细)", g_verbose_level);
    if (g_stats_interval > 0) {
      Info("统计信息打印间隔: {} 秒", g_stats_interval);
    }
    
    // 7. 主循环 - 保持程序运行
    uint64_t last_stats_time = std::time(nullptr);
    while (g_running) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      
      // 定期打印统计信息
      if (g_stats_interval > 0) {
        uint64_t now = std::time(nullptr);
        if (now - last_stats_time >= g_stats_interval) {
          PrintStatistics();
          last_stats_time = now;
        }
      }
      
      // 可以在这里添加其他逻辑，比如：
      // - 查询设备状态
      // - 处理控制命令
      // - 监控采集状态等
    }
    
    // 8. 清理资源
    Info("正在停止采集...");
    
    // 打印最终统计信息
    PrintStatistics();
    
    if (g_agent) {
      g_agent->DelBoard(resource_id);
      g_agent.reset();
    }
    
    Info("IEC61850独立采集程序已停止");
    
  } catch (const std::exception& e) {
    Error("程序异常: {}", e.what());
    return -1;
  }
  
  return 0;
}
