#ifndef SHM_IMPLEMENT_H
#define SHM_IMPLEMENT_H

#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <semaphore.h>
#include <stdio.h>
#include <error.h>
#include <fcntl.h>
#include <map>
#include <mutex>
#include "xshm.h"
/*
 * 1. key_t ftok(const char *path, int id)：获取文件设备编号
 *        ftok根据path和id创建一个关键字key_t，id不得为0，
 *        generate a key_t type System V IPC key, suitable for use with msgget, semget, shmget
 *     example: key_t key = ftok("/dev/shm/myshm2", 0);
 *
 * 2. int shmget(key_t key, size_t size, int shmflg):得到一个共享内存标识符，或创建一个共享内存对象并返回共享内存标识符
 *     key: 来源于ftok的返回值
 *     size: 共享内存大小
 *     shmflg: IPC_CREATE-如果内核中不存在与key相等的共享内存，则新建一个共享内存; 否则返回此共享内存的标识符，适用于消费者
 *             IPC_EXCL-如果不存在则新建，否则则报错，适用于生产者
 *     返回值：-1 错误
 *             >=0 返回共享内存标识符
       example: int shm_id = shmget(key, 0x400000, IPC_CREAT | 0666);

 *  3. void *shmat(int shmid, const void *shmaddr, int shmflg); 将共享内存的对象映射到调用进程的地址空间，随后可以向本地空间一样访问
 *     shmid: 共享内存标识符
 *     shmaddr: 指定共享内存出现在进程内存地址的什么位置，直接制定为nullptr，让内核自己决定一个合适的位置
 *     shmflg: SHM_RDONLY-只读模式，0-可读写，默认为0
 *     返回值: 映射成功后的共享内存地址
 *     example: char *p = (char *)shmat(shm_id, nullptr, 0);
 *
 *  4. int shmdt(const void *shmaddr): 断开与共享内存附加点的地址，禁止本进程访问此片内存共享
 *     shmaddr: 映射的共享内存的起始地址
 *     返回值：0-success，-1 error
 *
 *  5. int shmctl(int shmid, int cmd, struct shmid_ds *buf) 控制共享内存
 *     shmid: 共享内存标识符
 *     cmd: IPC_STAT: 获得共享内存的状态，把共享内存的shmid_ds结构复制到buf中
 *         IPC_SET:  改变共享内存的状态，把buf中的shmid_ds中的uid\gid\mode复制到共享内存的shmid_ds结构内
 *         IPC_RMID: 删除此片共享内存
 *     buf：共享内存管理结构体
 *     返回值：0：成功
 *            -1：错误
 * */


#define KEY_ID 1
#pragma pack(4)
class ShareMemory : public IShm {
public:
    ShareMemory(const string &operator_name);
    ShareMemory() = delete;
    ~ShareMemory();

    int SetOption(const string &shm_dir, int shm_file_id, int size);

    int Open(); //attach
    int Close(); //detach

    int Push(const char *data, int size);
    int Pop(string &data, int &size);
    int Clear(int addr_start = -1, int size = 0);//默认清除所有

    int Remove(); //delete

    int SetListenPort(int listen_port); //调用者开启监听
    int AddRemotePort(int remote_port); //发送端口列表

    int SetThreshold(int threshold_size, int threshold_time); //设置阈值size和时间

private:
    std::mutex m_mutex; //发送值队列控制锁
    string m_sShmDir; //共享内存的路径
    int m_iShmFileId; //共享内存的路径
    key_t m_key;  //key
    int m_iShmSize; //共享内存大小
    int m_iShmId; //共享内存标识符
    char *m_pShmAddr=nullptr;//attach成功后的地址
    string m_sOperatorName;

    //读写信号量
    sem_t *m_semr;
    sem_t *m_semw;
    int m_msg_num;



    std::map<int, sem_t *> m_vctRemoteRSem; //读取信号量

    uint64_t packageTotal=0;
    uint64_t packageRead=0;
    const int BlockSize=8*1024;

};
#pragma pack()
#endif