/**
 * Traceroute 功能示例程序
 * 
 * 编译方法:
 * g++ -o traceroute_test traceroute_example.cpp traceroute.cpp -I../../ -std=c++11
 * 
 * 运行方法 (需要root权限):
 * sudo ./traceroute_test [目标地址]
 * 
 * 示例:
 * sudo ./traceroute_test www.baidu.com
 * sudo ./traceroute_test 8.8.8.8
 * 
 * 查看日志:
 * cat /opt/log/traceroute.log
 * tail -f /opt/log/traceroute.log
 */

#include "traceroute.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string target = "www.baidu.com";
    
    if (argc > 1) {
        target = argv[1];
    }

    std::cout << "╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Traceroute 网络诊断工具             ║" << std::endl;
    std::cout << "║   日志保存位置: /opt/log/traceroute.log ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;

    std::cout << "========== 标准Traceroute (每跳3次探测) ==========" << std::endl;
    traceroute(target);
    
    std::cout << "\n========== 按顺序Traceroute (每跳1次探测) ==========" << std::endl;
    tracerouteByOrder(target);
    
    std::cout << "\n✓ 探测完成！查看日志: tail -f /opt/log/traceroute.log" << std::endl;
    
    return 0;
}

