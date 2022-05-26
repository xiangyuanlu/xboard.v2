//
// Created by QT-20210609 on 2022/4/18.
//

#ifndef LIBIEC61850_IEC61850CONNECTION_H
#define LIBIEC61850_IEC61850CONNECTION_H

#include "iec61850_client.h"
#include <map>
#include <string>
#include <memory>
#include <mutex>
#include <thread>
#include <condition_variable>
#include "hal_thread.h"
#include <iostream>
#include <pthread.h>

class iec61850connection {
public:
    std::mutex mu; //保护 running conn
    IedConnection RunningConn; // 这个其实是指针

    std::mutex mu_cv; //保护 cv
    std::condition_variable cv;

    IedConnection ConnA;
    IedConnection ConnB;
    std::string IPA;
    std::string IPB;
    std::string RunningIP;

    std::thread TcpAliveKeeper;
    std::thread TcpRecoverer;

    std::mutex mu_terminalflag;
    bool terminalflag = 1;
    void setTerminalFlag(bool i);
    bool getTerminalFlag();

    iec61850connection();
    ~iec61850connection();

    IedClientError Connect(std::string ip1, std::string ip2, int port);
    IedClientError Connect(const char* ip1, int port);
    IedConnection GetRunningConn();
    std::string GetRunningIP();
    void Close();

    IedConnection GetConnection();

};

void ConnectionListen(iec61850connection* c, const char *ip1, const char *ip2, int port);




#endif //LIBIEC61850_IEC61850CONNECTION_H
