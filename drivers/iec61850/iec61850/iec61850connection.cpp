//
// Created by QT-20210609 on 2022/4/18.
//

#include "iec61850connection.h"
#include <thread>



iec61850connection::iec61850connection() {
    this->terminalflag = true;
    ConnA = IedConnection_create();
    ConnB = IedConnection_create();
}

iec61850connection::~iec61850connection() {
    std::cout<<"iec61850 connection exit"<<std::endl;
    setTerminalFlag(false);
    // 等待结束
    if(TcpAliveKeeper.joinable())
        TcpAliveKeeper.join();
    if(TcpRecoverer.joinable())
        TcpRecoverer.join();
    IedConnection_destroy(ConnA);
    IedConnection_destroy(ConnB);
}

// TODO: 负责重新连接
void ConnectionRecoverer(iec61850connection* c, const char *ip1, const char *ip2, int port){
    IedClientError err;
    while(1){
        std::unique_lock<std::mutex> lock(c->mu_cv);
        c->cv.wait_for(lock, std::chrono::seconds(1));
        if (c->getTerminalFlag() == 0){
            std::cout<<"ConnectionRecoverer exit"<<std::endl;
            lock.unlock();
            return;
        }
        lock.unlock();
        if(IedConnection_getState(c->ConnA) != IED_STATE_CONNECTED){
            IedConnection_connect(c->ConnA, &err, ip1, port);
        }
        if(IedConnection_getState(c->ConnB) != IED_STATE_CONNECTED){
            IedConnection_connect(c->ConnB, &err, ip2, port);
        }
    }
}

void ConnectionListen(iec61850connection* c, const char *ip1, const char *ip2, int port) {
    IedClientError err;
    bool flag;
    while(1){

        // 1. 隔1秒检查一次state
        while(IedConnection_getState(c->GetConnection()) == IED_STATE_CONNECTED){
            std::unique_lock<std::mutex> lock(c->mu_cv);
            c->cv.wait_for(lock, std::chrono::milliseconds (1000));
            if(c->getTerminalFlag() == false){
                std::cout<<"connection exit"<<std::endl;
                return;
            }
        }

        // 2.查看哪个网络是可用的
        {
            std::unique_lock<std::mutex> lock(c->mu);
            while(1){
                std::unique_lock<std::mutex> cv_lock(c->mu_cv);
                c->cv.wait_for(cv_lock, std::chrono::milliseconds (100));
                if(c->terminalflag == 0){
                    std::cout<<"connection exit"<<std::endl;
                    c->mu.unlock();
                    return;
                }

                if(IedConnection_getState(c->ConnA) == IED_STATE_CONNECTED){
                    flag = 0;
                    break;
                }
                if(IedConnection_getState(c->ConnB) == IED_STATE_CONNECTED){
                    flag = 1;
                    break;
                }
            }

            // 设置running的网络
            if (flag == 0){
                c->RunningConn = c->ConnA;
                c->RunningIP = c->IPA;
                std::cout<<"change to ethernet A"<<std::endl;
            }
            else{
                c->RunningConn = c->ConnB;
                c->RunningIP = c->IPB;
                std::cout<<"change to ethernet B"<<std::endl;
            }
        }

        // 3.换网完成，通知变量
        {
            std::unique_lock<std::mutex> cv_lock(c->mu_cv);
            c->cv.notify_all();
        }
    }
}

IedClientError iec61850connection::Connect(std::string ip1, std::string ip2, int port) {
    std::cout<<"---"<<std::endl;
    IedClientError err;
    IPA = ip1;
    std::cout<<"ip1:"<<IPA.c_str()<<" "<<port<<std::endl;
    IedConnection_connect(ConnA, &err, IPA.c_str(), port);
    if (err != IED_ERROR_OK) {
        return err;
    }
    IPB = ip2;
    std::cout<<"ip2:"<<IPA.c_str()<<" "<<port<<std::endl;
    IedConnection_connect(ConnB, &err, IPB.c_str(), port);
    if (err != IED_ERROR_OK) {
        return err;
    }
    
    
    RunningConn = ConnA;
    RunningIP = ip1;

    TcpAliveKeeper = std::thread(ConnectionListen, this, IPA.c_str(), IPB.c_str(), port);
    TcpRecoverer = std::thread(ConnectionRecoverer, this, IPA.c_str(), IPB.c_str(), port);

    return IED_ERROR_OK;
}

IedClientError iec61850connection::Connect(const char *ip1, int port) {
    IedClientError err;
    IPA = ip1;
    IedConnection_connect(ConnA, &err, ip1, port);
    if (err != IED_ERROR_OK) {
        return err;
    }

    RunningConn = ConnA;
    RunningIP = ip1;

    return IED_ERROR_OK;
}


void iec61850connection::Close() {
    IedConnection_close(ConnA);
    IedConnection_close(ConnB);
}

IedConnection iec61850connection::GetConnection() {
    mu.lock();
    auto conn = this->RunningConn;
    mu.unlock();
    return conn;
}



IedConnection iec61850connection::GetRunningConn() {
    mu.lock();
    auto c = RunningConn;
    mu.unlock();

    return c;
}

std::string iec61850connection::GetRunningIP() {
    mu.lock();
    auto c = RunningIP;
    mu.unlock();

    return c;
}

void iec61850connection::setTerminalFlag(bool i) {
    {
        std::lock_guard<std::mutex> guard(mu_terminalflag);
        terminalflag = i;
    }
    {
        std::lock_guard<std::mutex> guard_mu(mu_cv);
        cv.notify_all();
    }

}

bool iec61850connection::getTerminalFlag() {
    std::lock_guard<std::mutex> guard(mu_terminalflag);
    return terminalflag;
}









