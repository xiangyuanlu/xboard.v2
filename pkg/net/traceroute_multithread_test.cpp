/**
 * Traceroute 多线程测试程序
 * 
 * 用于验证多线程环境下日志记录的线程安全性
 * 确保不同线程的traceroute输出在日志文件中不会交叉混淆
 * 
 * 编译方法:
 * g++ -o traceroute_mt_test traceroute_multithread_test.cpp traceroute.cpp \
 *     -I../../ -std=c++11 -pthread
 * 
 * 运行方法 (需要root权限):
 * sudo ./traceroute_mt_test
 * 
 * 查看日志:
 * cat /opt/log/traceroute.log
 * 
 * 注意: 每个线程的完整traceroute记录应该是连续的，不会被其他线程打断
 */

#include "traceroute.h"
#include <iostream>
#include <thread>
#include <vector>
#include <string>
#include <chrono>

// 测试目标列表
const std::vector<std::string> test_targets = {
    "www.baidu.com",
    "www.google.com",
    "www.qq.com",
    "www.taobao.com",
    "www.sina.com.cn"
};

// 线程工作函数
void worker_thread(int thread_id, const std::string& target) {
    std::cout << "\n[线程 " << thread_id << "] 开始traceroute: " << target << std::endl;
    
    // 执行traceroute
    tracerouteByOrder(target);
    
    std::cout << "[线程 " << thread_id << "] 完成traceroute: " << target << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Traceroute 多线程测试工具           ║" << std::endl;
    std::cout << "║   验证日志文件的线程安全性             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;

    int num_threads = 5;
    if (argc > 1) {
        num_threads = std::atoi(argv[1]);
        if (num_threads < 1 || num_threads > 20) {
            std::cerr << "错误: 线程数量应该在1-20之间" << std::endl;
            return 1;
        }
    }

    std::cout << "测试配置:" << std::endl;
    std::cout << "  - 线程数量: " << num_threads << std::endl;
    std::cout << "  - 测试目标: " << test_targets.size() << " 个" << std::endl;
    std::cout << "  - 日志文件: /opt/log/traceroute.log" << std::endl;
    std::cout << std::endl;
    
    std::cout << "测试目标列表:" << std::endl;
    for (size_t i = 0; i < test_targets.size() && i < (size_t)num_threads; ++i) {
        std::cout << "  " << (i+1) << ". " << test_targets[i] << std::endl;
    }
    std::cout << std::endl;

    std::cout << "========================================" << std::endl;
    std::cout << "开始多线程测试..." << std::endl;
    std::cout << "========================================" << std::endl;

    // 记录开始时间
    auto start_time = std::chrono::high_resolution_clock::now();

    // 创建多个线程并发执行traceroute
    std::vector<std::thread> threads;
    for (int i = 0; i < num_threads; ++i) {
        std::string target = test_targets[i % test_targets.size()];
        threads.emplace_back(worker_thread, i + 1, target);
        
        // 稍微错开启动时间，让并发更明显
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // 等待所有线程完成
    for (auto& t : threads) {
        if (t.joinable()) {
            t.join();
        }
    }

    // 记录结束时间
    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time);

    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "测试完成！" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "总用时: " << duration.count() << " 秒" << std::endl;
    std::cout << "完成线程: " << num_threads << " 个" << std::endl;
    std::cout << std::endl;
    
    std::cout << "验证步骤:" << std::endl;
    std::cout << "1. 查看日志文件: cat /opt/log/traceroute.log" << std::endl;
    std::cout << "2. 检查每个线程的记录是否完整连续" << std::endl;
    std::cout << "3. 确认不同线程的输出没有交叉混淆" << std::endl;
    std::cout << "4. 每个traceroute记录应该有明确的线程ID标识" << std::endl;
    std::cout << std::endl;
    
    std::cout << "提示: 使用 grep 按线程ID过滤日志" << std::endl;
    std::cout << "例如: grep '线程:' /opt/log/traceroute.log" << std::endl;
    std::cout << std::endl;

    return 0;
}

