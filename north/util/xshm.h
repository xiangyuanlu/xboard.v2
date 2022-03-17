/* Author: chenjunjie
 * Time: 2020-3-26
 * Description: 作为共享内存的通用模块，应用于各个进程间共享数据
 * 本模块不提供信号量维持读写同步，而是基于udp C/S机制，完成通知
 * 流程：
 *   生产者：写入共享内存后，通知各个注册的client。
 *   消费者：收到通知后及时取出内容
 *   注意点：生产者将内容不断追加到共享内存，但不关心消费者是否取到数据
 * shm_manager: 对外接口类
 * share_memory: 实现类
 * */

#ifndef X_SHM_H
#define X_SHM_H
#include <map>
#include <string>
#include <iostream>
#include <string.h>

using namespace std;

#define TEMP_BUF_SIZE 1000
#define SHM_BUF_DEFAULT_SIZE 1048576 //(1024*1024)

struct TShmSignal {
    int iStartPos;
    int iSize;
    string sMsg;
};

class IShm {
public:
    virtual int SetOption(const string &shm_dir, int shm_file_id, int size) = 0;

    virtual int Open(/*bool read_only = false*/) = 0;
    virtual int Close() = 0;
    virtual int Remove() = 0;

    virtual int Push(const char *data, int size) = 0;
    virtual int Pop(string &data, int &size) = 0;
    virtual int Clear(int addr_start = -1, int size = 0) = 0; //addr_start = -1: clear all

    virtual int SetListenPort(int listen_port) = 0;
    virtual int AddRemotePort(int remote_port) = 0;

    virtual int SetThreshold(int threshold_size, int threshold_time) = 0; //设置阈值size和时间

    virtual ~IShm(){} //抽象类的析构设置为虚析构，避免造成内存泄露
};

IShm *GetShm(const string &name);

void DestroyShm(IShm **pShm);

#endif