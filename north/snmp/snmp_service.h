#pragma once

#include <memory>
#include <string>
#include <thread>

namespace xbrother {
namespace xboard {
typedef unsigned char cbyte;

class SnmpService {
public:
    static SnmpService& GetInstance() {
        static SnmpService instance;
        return instance;
    }
    SnmpService(const SnmpService&) = delete;
    SnmpService& operator=(const SnmpService&) = delete;

    // params: port:161;version:v1, chen spllit strings to map and get per param
    void Init(std::string params);
    int Update(std::string params);
    bool Start();
    int Stop();

private:
    bool startServer();
    void stopServer();
    void CheckAndProcess();
    void handleReq();

private:
    SnmpService();
    bool m_bRunFlag;
    int m_fdUdpSocket;
    std::thread m_threadCheckAndProcess;
    uint32_t lastNorthTime;
};

}  // namespace xboard
}  // namespace xbrother