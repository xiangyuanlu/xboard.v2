#include "pkg/net/traceroute.h"
//#include "pkg/util/log/log.h"
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <fstream>
#include <vector>
#include <sys/stat.h>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <mutex>
#include <thread>

// 日志文件路径和大小限制
const char* LOG_FILE_PATH = "/opt/log/traceroute.log";
const long MAX_LOG_SIZE = 10 * 1024 * 1024;  // 10MB

// 全局互斥锁，保护日志文件写入
static std::mutex g_log_mutex;

// 获取当前时间戳字符串
std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S");
    ss << "." << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

// 获取文件大小
long getFileSize(const char* filename) {
    struct stat st;
    if (stat(filename, &st) == 0) {
        return st.st_size;
    }
    return 0;
}

// 日志文件轮转
void rotateLogFile() {
    // 生成备份文件名（带时间戳）
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    
    std::stringstream backup_name;
    backup_name << "/opt/log/traceroute_"
                << std::put_time(std::localtime(&time_t_now), "%Y%m%d_%H%M%S")
                << ".log";
    
    // 重命名当前日志文件
    if (rename(LOG_FILE_PATH, backup_name.str().c_str()) == 0) {
        std::cout << "日志文件已轮转: " << backup_name.str() << std::endl;
    } else {
        std::cerr << "警告: 无法轮转日志文件: " << strerror(errno) << std::endl;
    }
}

// 检查并处理日志文件大小
void checkLogFileSize() {
    long file_size = getFileSize(LOG_FILE_PATH);
    if (file_size >= MAX_LOG_SIZE) {
        rotateLogFile();
    }
}

// 确保日志目录存在
bool ensureLogDirectory() {
    struct stat st;
    if (stat("/opt/log", &st) == -1) {
        if (mkdir("/opt/log", 0755) == -1) {
            std::cerr << "警告: 无法创建日志目录 /opt/log: " << strerror(errno) << std::endl;
            return false;
        }
    }
    return true;
}

// 打开日志文件（追加模式）
std::ofstream openLogFile() {
    ensureLogDirectory();
    
    // 检查文件大小，如果超过限制则轮转
    checkLogFileSize();
    
    std::ofstream logFile(LOG_FILE_PATH, std::ios::app);
    if (!logFile.is_open()) {
        std::cerr << "警告: 无法打开日志文件 " << LOG_FILE_PATH << ": " 
                  << strerror(errno) << std::endl;
    }
    return logFile;
}

// 原子地写入完整的日志内容（线程安全）
void writeLogAtomic(const std::string& content) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    
    ensureLogDirectory();
    checkLogFileSize();
    
    std::ofstream logFile(LOG_FILE_PATH, std::ios::app);
    if (logFile.is_open()) {
        logFile << content;
        logFile.flush();
        logFile.close();
    } else {
        std::cerr << "警告: 无法打开日志文件 " << LOG_FILE_PATH << ": " 
                  << strerror(errno) << std::endl;
    }
}

// 同时输出到控制台和日志文件（已废弃，保留用于兼容）
void logOutput(std::ofstream& logFile, const std::string& message, bool newline = true) {
    if (newline) {
        std::cout << message << std::endl;
        if (logFile.is_open()) {
            logFile << message << std::endl;
            logFile.flush();
        }
    } else {
        std::cout << message;
        if (logFile.is_open()) {
            logFile << message;
            logFile.flush();
        }
    }
}

// ICMP校验和计算
unsigned short calculateChecksum(void* b, int len) {
    unsigned short* buf = (unsigned short*)b;
    unsigned int sum = 0;
    unsigned short result;

    for (sum = 0; len > 1; len -= 2) {
        sum += *buf++;
    }
    if (len == 1) {
        sum += *(unsigned char*)buf;
    }
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    result = ~sum;
    return result;
}

// 发送ICMP Echo请求
bool sendICMPRequest(int sockfd, const sockaddr_in& dest_addr, int ttl, int seq) {
    // 设置TTL
    if (setsockopt(sockfd, IPPROTO_IP, IP_TTL, &ttl, sizeof(ttl)) < 0) {
        //ComError("设置TTL失败: {}", strerror(errno));
        return false;
    }

    // 构造ICMP包
    char packet[64] = {0};
    struct icmp* icmp_hdr = (struct icmp*)packet;
    
    icmp_hdr->icmp_type = ICMP_ECHO;
    icmp_hdr->icmp_code = 0;
    icmp_hdr->icmp_id = getpid();
    icmp_hdr->icmp_seq = seq;
    icmp_hdr->icmp_cksum = 0;
    icmp_hdr->icmp_cksum = calculateChecksum(icmp_hdr, sizeof(packet));

    // 发送数据包
    if (sendto(sockfd, packet, sizeof(packet), 0, 
               (struct sockaddr*)&dest_addr, sizeof(dest_addr)) <= 0) {
        //ComError("发送ICMP包失败: {}", strerror(errno));
        return false;
    }

    return true;
}

// 接收ICMP响应
bool receiveICMPReply(int sockfd, std::string& hop_ip, int& hop_type, double& rtt_ms) {
    char recv_buf[512];
    struct sockaddr_in from_addr;
    socklen_t from_len = sizeof(from_addr);
    
    struct timeval tv;
    tv.tv_sec = 1;  // 1秒超时
    tv.tv_usec = 0;
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sockfd, &readfds);

    struct timeval start, end;
    gettimeofday(&start, NULL);

    int ret = select(sockfd + 1, &readfds, NULL, NULL, &tv);
    if (ret <= 0) {
        hop_ip = "*";
        return false;  // 超时或错误
    }

    ssize_t bytes = recvfrom(sockfd, recv_buf, sizeof(recv_buf), 0, 
                             (struct sockaddr*)&from_addr, &from_len);
    
    gettimeofday(&end, NULL);
    
    if (bytes < 0) {
        hop_ip = "*";
        return false;
    }

    // 计算RTT
    rtt_ms = (end.tv_sec - start.tv_sec) * 1000.0 + 
             (end.tv_usec - start.tv_usec) / 1000.0;

    // 获取响应的IP地址
    char ip_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &from_addr.sin_addr, ip_str, sizeof(ip_str));
    hop_ip = ip_str;

    // 解析ICMP响应类型
    struct ip* ip_hdr = (struct ip*)recv_buf;
    int ip_hdr_len = ip_hdr->ip_hl * 4;
    struct icmp* icmp_reply = (struct icmp*)(recv_buf + ip_hdr_len);
    
    hop_type = icmp_reply->icmp_type;

    return true;
}

// 解析主机名到IP地址
bool resolveHostname(const std::string& target, struct sockaddr_in& addr) {
    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_RAW;
    hints.ai_protocol = IPPROTO_ICMP;

    int status = getaddrinfo(target.c_str(), NULL, &hints, &res);
    if (status != 0) {
        //ComError("无法解析主机 {}: {}", target, gai_strerror(status));
        return false;
    }

    memcpy(&addr, res->ai_addr, sizeof(sockaddr_in));
    freeaddrinfo(res);
    return true;
}

// 跟踪路由 - 并发方式
void traceroute(const std::string& target) {
    // 使用stringstream收集所有输出，最后一次性写入（保证线程安全）
    std::stringstream output_buffer;
    std::stringstream console_output;
    
    // 获取线程ID
    std::ostringstream thread_id_stream;
    thread_id_stream << std::this_thread::get_id();
    std::string thread_id = thread_id_stream.str();
    
    // 构建输出
    output_buffer << "\n========================================\n";
    output_buffer << "[" << getCurrentTimestamp() << "] [线程:" << thread_id << "] 开始跟踪路由到 " << target << "\n";
    output_buffer << "========================================\n";

    // 解析目标地址
    struct sockaddr_in dest_addr;
    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;

    if (!resolveHostname(target, dest_addr)) {
        output_buffer << "[错误] 无法解析目标地址: " << target << "\n";
        output_buffer << "========================================\n\n";
        
        std::cout << output_buffer.str();
        writeLogAtomic(output_buffer.str());
        return;
    }

    char dest_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &dest_addr.sin_addr, dest_ip, sizeof(dest_ip));
    output_buffer << "目标地址: " << dest_ip << "\n";

    // 创建原始套接字
    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (sockfd < 0) {
        output_buffer << "[错误] 创建socket失败 (需要root权限): " << strerror(errno) << "\n";
        output_buffer << "========================================\n\n";
        
        std::cout << output_buffer.str();
        writeLogAtomic(output_buffer.str());
        return;
    }

    const int max_hops = 10;
    const int num_probes = 3;  // 每跳发送3个探测包
    bool reached_dest = false;

    for (int ttl = 1; ttl <= max_hops && !reached_dest; ++ttl) {
        std::stringstream line_ss;
        line_ss << ttl << "  ";
        
        std::vector<std::string> hop_ips;
        std::vector<double> rtts;
        
        for (int probe = 0; probe < num_probes; ++probe) {
            if (!sendICMPRequest(sockfd, dest_addr, ttl, ttl * 1000 + probe)) {
                hop_ips.push_back("*");
                rtts.push_back(-1);
                continue;
            }

            std::string hop_ip;
            int hop_type;
            double rtt_ms;
            
            if (receiveICMPReply(sockfd, hop_ip, hop_type, rtt_ms)) {
                hop_ips.push_back(hop_ip);
                rtts.push_back(rtt_ms);
                
                // 检查是否到达目标
                if (hop_type == ICMP_ECHOREPLY) {
                    reached_dest = true;
                }
            } else {
                hop_ips.push_back("*");
                rtts.push_back(-1);
            }
        }

        // 打印当前跳的结果
        std::string current_hop = "";
        for (size_t i = 0; i < hop_ips.size(); ++i) {
            if (i == 0 || hop_ips[i] != hop_ips[i-1]) {
                if (!current_hop.empty()) {
                    line_ss << current_hop << "  ";
                }
                current_hop = hop_ips[i];
            }
            
            if (rtts[i] >= 0) {
                line_ss << rtts[i] << " ms  ";
            } else {
                line_ss << "*  ";
            }
        }
        
        if (!current_hop.empty() && current_hop != "*") {
            // 尝试反向解析主机名
            struct sockaddr_in sa;
            sa.sin_family = AF_INET;
            inet_pton(AF_INET, current_hop.c_str(), &sa.sin_addr);
            
            char hostname[NI_MAXHOST];
            if (getnameinfo((struct sockaddr*)&sa, sizeof(sa), 
                          hostname, sizeof(hostname), NULL, 0, 0) == 0) {
                line_ss << "(" << hostname << ")";
            }
            line_ss << " " << current_hop;
        }
        
        output_buffer << line_ss.str() << "\n";
    }

    close(sockfd);
    output_buffer << "[" << getCurrentTimestamp() << "] [线程:" << thread_id << "] 跟踪完成\n";
    output_buffer << "========================================\n\n";
    
    // 输出到控制台
    std::cout << output_buffer.str();
    
    // 原子地写入日志文件（线程安全）
    writeLogAtomic(output_buffer.str());
}

// 跟踪路由 - 按顺序逐跳方式（线程安全）
void tracerouteByOrder(const std::string& target) {
    // 使用stringstream收集所有输出，最后一次性写入（保证线程安全）
    std::stringstream output_buffer;
    
    // 获取线程ID
    std::ostringstream thread_id_stream;
    thread_id_stream << std::this_thread::get_id();
    std::string thread_id = thread_id_stream.str();
    
    // 构建输出
    output_buffer << "\n========================================\n";
    output_buffer << "[" << getCurrentTimestamp() << "] [线程:" << thread_id << "] 开始按顺序跟踪路由到 " << target << "\n";
    output_buffer << "========================================\n";

    // 解析目标地址
    struct sockaddr_in dest_addr;
    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;

    if (!resolveHostname(target, dest_addr)) {
        output_buffer << "[错误] 无法解析目标地址: " << target << "\n";
        output_buffer << "========================================\n\n";
        
        std::cout << output_buffer.str();
        writeLogAtomic(output_buffer.str());
        return;
    }

    char dest_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &dest_addr.sin_addr, dest_ip, sizeof(dest_ip));
    output_buffer << "目标地址: " << dest_ip << "\n";

    // 创建原始套接字
    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (sockfd < 0) {
        output_buffer << "[错误] 创建socket失败 (需要root权限): " << strerror(errno) << "\n";
        output_buffer << "========================================\n\n";
        
        std::cout << output_buffer.str();
        writeLogAtomic(output_buffer.str());
        return;
    }

    const int max_hops = 10;
    bool reached_dest = false;

    for (int ttl = 1; ttl <= max_hops && !reached_dest; ++ttl) {
        std::stringstream line_ss;
        line_ss << ttl << "  ";
        
        // 每跳只发送一个探测包
        if (!sendICMPRequest(sockfd, dest_addr, ttl, ttl)) {
            line_ss << "*";
            output_buffer << line_ss.str() << "\n";
            continue;
        }

        std::string hop_ip;
        int hop_type;
        double rtt_ms;
        
        if (receiveICMPReply(sockfd, hop_ip, hop_type, rtt_ms)) {
            line_ss << hop_ip << "  " << rtt_ms << " ms";
            
            // 尝试反向解析主机名
            struct sockaddr_in sa;
            sa.sin_family = AF_INET;
            inet_pton(AF_INET, hop_ip.c_str(), &sa.sin_addr);
            
            char hostname[NI_MAXHOST];
            if (getnameinfo((struct sockaddr*)&sa, sizeof(sa), 
                          hostname, sizeof(hostname), NULL, 0, 0) == 0) {
                line_ss << " (" << hostname << ")";
            }
            
            // 检查是否到达目标
            if (hop_type == ICMP_ECHOREPLY) {
                reached_dest = true;
                line_ss << " [目标已到达]";
            }
        } else {
            line_ss << "* (超时)";
        }
        
        output_buffer << line_ss.str() << "\n";
    }

    close(sockfd);
    output_buffer << "[" << getCurrentTimestamp() << "] [线程:" << thread_id << "] 跟踪完成\n";
    output_buffer << "========================================\n\n";
    
    // 输出到控制台
    std::cout << output_buffer.str();
    
    // 原子地写入日志文件（线程安全）
    writeLogAtomic(output_buffer.str());
}