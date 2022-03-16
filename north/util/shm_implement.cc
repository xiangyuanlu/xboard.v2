#include "shm_implement.h"

#include <chrono>
#include <unistd.h>
#include <stdlib.h>
#include <thread>


/* Table of CRC values for high-order byte */
static const uint8_t table_crc_hi[] = {
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
    0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
    0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
    0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
    0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
    0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
    0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
    0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
    0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
    0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
    0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
    0x80, 0x41, 0x00, 0xC1, 0x81, 0x40
};

/* Table of CRC values for low-order byte */
static const uint8_t table_crc_lo[] = {
    0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06,
    0x07, 0xC7, 0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C, 0x0D, 0xCD,
    0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09,
    0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9, 0x1B, 0xDB, 0xDA, 0x1A,
    0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC, 0x14, 0xD4,
    0xD5, 0x15, 0xD7, 0x17, 0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3,
    0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3,
    0xF2, 0x32, 0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4,
    0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
    0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29,
    0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF, 0x2D, 0xED,
    0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26,
    0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21, 0x20, 0xE0, 0xA0, 0x60,
    0x61, 0xA1, 0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67,
    0xA5, 0x65, 0x64, 0xA4, 0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F,
    0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68,
    0x78, 0xB8, 0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA, 0xBE, 0x7E,
    0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
    0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71,
    0x70, 0xB0, 0x50, 0x90, 0x91, 0x51, 0x93, 0x53, 0x52, 0x92,
    0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C,
    0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E, 0x5A, 0x9A, 0x9B, 0x5B,
    0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89, 0x4B, 0x8B,
    0x8A, 0x4A, 0x4E, 0x8E, 0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C,
    0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42,
    0x43, 0x83, 0x41, 0x81, 0x80, 0x40
};

static uint16_t crc16(uint8_t *buffer, uint16_t buffer_length)
{
    uint8_t crc_hi = 0xFF; /* high CRC byte initialized */
    uint8_t crc_lo = 0xFF; /* low CRC byte initialized */
    unsigned int i; /* will index into CRC lookup */

    /* pass through message buffer */
    while (buffer_length--) {
        i = crc_hi ^ *buffer++; /* calculate the CRC  */
        crc_hi = crc_lo ^ table_crc_hi[i];
        crc_lo = table_crc_lo[i];
    }

    return (crc_hi << 8 | crc_lo);
}


ShareMemory::ShareMemory(const string &operator_name):BlockSize(8*1024) {
    m_pShmAddr = nullptr;
    m_sOperatorName = operator_name;
    m_semr = nullptr;
    m_semw = nullptr;
    m_msg_num = 0;
}

ShareMemory::~ShareMemory() {
    if (m_iShmId >= 0) {
        Close();
    }
    if (m_semr) {
        sem_close(m_semr);
    }
    if (m_semw) {
        sem_close(m_semw);
    }

    for (auto &iter : m_vctRemoteRSem) {
        if (iter.second != nullptr) {
            sem_close(iter.second);
        }
    }
}

int ShareMemory::SetOption(const string &shm_dir, int shm_file_id, int size) {
    m_sShmDir = shm_dir;
    m_iShmFileId = shm_file_id;
    m_iShmSize = size;
    return 0;
}

int ShareMemory::Open() {
    //获取共享内存的key
    m_key = ftok(m_sShmDir.c_str(), m_iShmFileId);
    std::cout << "m_sShmDir:"<< m_sShmDir<<std::endl;
    std::cout<<"m_key:" << m_key << std::endl;
    if (m_key < 0) {
        cout << "ftok fail" << endl;
        return -1;
    }

    //创建或获取共享内存
    m_iShmId = shmget(m_key, m_iShmSize, IPC_CREAT | IPC_EXCL | 0666);//内存创建者拥有读写权限，其余用户创建的进程只能读取
    if (m_iShmId < 0) {
        cout << "create fail, try open" << endl;
        m_iShmId = shmget(m_key, m_iShmSize, IPC_CREAT);
    }

    if (m_iShmId < 0) {
        cout << "shmget fail" << endl;
        return -1;
    }

    //映射共享内存 到 进程内存
    m_pShmAddr = (char *) shmat(m_iShmId, nullptr, 0);
    if (m_pShmAddr == nullptr) {
        cout << "shmat fail" << endl;
        return -1;
    }

    string temp = "shm_" + to_string(m_iShmFileId) + "_w";
    m_semw = sem_open(temp.c_str(),  O_CREAT | O_RDWR, 0666, 1);
    if (m_semw == SEM_FAILED) {
        cout<<"sem_open m_semw error:"<<temp.c_str()<<endl;
        return -1;
    }
    return 0;
}

int ShareMemory::Push(const char *data, int size) {
    if(m_iShmFileId==2){
         if(data && size < 8168){    //8168 = 1024*8 - 24
            std::lock_guard <std::mutex> guard(m_mutex);

            if(m_pShmAddr==nullptr) return 1;

            packageTotal++;
            int blkNum=m_iShmSize/BlockSize;
            int index=(packageTotal-1)%blkNum;

            memcpy(m_pShmAddr+index*BlockSize+16,&size,sizeof(uint32_t)); //size [16]
            uint32_t crc=crc16((uint8_t*)data,size);
            memcpy(m_pShmAddr+index*BlockSize+20,&crc,sizeof(uint32_t)); //crc [20]

            memcpy(m_pShmAddr+index*BlockSize+32,data,size);

            memcpy(m_pShmAddr,(char*)(&packageTotal),sizeof(packageTotal));

            uint64_t packTotalChk=~packageTotal;
            memcpy(m_pShmAddr+8,(char*)(&packTotalChk),sizeof(packTotalChk));
            return 0;
         }
    }
    std::lock_guard <std::mutex> guard(m_mutex);
    int send_len = 0;
    if (m_msg_num > 255) {
        m_msg_num = 0;
    } else {
        m_msg_num++;
    }
    int hend_len = sizeof(int) * 2 + sizeof(uint32_t);//存消息序号+存消息长度+校验码
    while (size > send_len) {
        bool bSleep = false;
        for (auto &iter : m_vctRemoteRSem) {
            if (sem_trywait(m_semw) != 0) {
                bSleep = true;
            }
        }
        if (bSleep) {
            usleep(1000000);//sleep 1s
            cout<<"ShareMemory::Push usleep m_iShmFileId:"<<m_iShmFileId<<endl;
        }
        memset(m_pShmAddr, 0, m_iShmSize);
        memcpy(m_pShmAddr, &m_msg_num, sizeof(int));
        memcpy(m_pShmAddr + sizeof(int), &size, sizeof(int));
        if (size - send_len - hend_len >= m_iShmSize) {
            int len = m_iShmSize - hend_len -1;
            memcpy(m_pShmAddr + hend_len, data + send_len, len);

            uint32_t crc=crc16((uint8_t*)(data + send_len),len);
            memcpy(m_pShmAddr + sizeof(int)*2, &crc, sizeof(uint32_t));

            send_len += m_iShmSize - hend_len -1;
        } else {
            memcpy(m_pShmAddr + hend_len, data + send_len, size - send_len);

            uint32_t crc = crc16((uint8_t*)(data + send_len),size - send_len);
            memcpy(m_pShmAddr + sizeof(int)*2, &crc, sizeof(uint32_t));

            send_len = size;
        }

        for (auto &iter : m_vctRemoteRSem) {
            while (true) {//确保当读取程序未启动时，再启动后只收到一次读取信号量
                if (sem_trywait(iter.second) != 0) {//先置零
                    break;
                }
            }
            sem_post(iter.second);//再加1
        }
    }

    //cout<<"ShareMemory::Push end m_iShmFileId:"<<m_iShmFileId<<" size:"<<size<<endl;
    return 0;
}


int ShareMemory::Pop(string &data, int &size) {
    if(m_iShmFileId==2){

        uint64_t pckNum=*(uint64_t *) m_pShmAddr;
        uint64_t pckNumChk=*(uint64_t *) (m_pShmAddr+8);
        if(pckNum!=~pckNumChk){
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            size=-1;
            return 0;
        }
        if(pckNum<=packageRead){
            packageRead=pckNum;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            size=-2;
            return 0;
        }
        int blkNum=m_iShmSize/BlockSize;
        if(packageRead<pckNum-blkNum){
            packageRead=pckNum-blkNum;
        }
        int index=(packageRead-1)%blkNum;

        uint32_t dataLen = *(uint32_t *) (m_pShmAddr+index*BlockSize+16);
        uint32_t dataCRC = *(uint32_t *) (m_pShmAddr+index*BlockSize+20);
        if(dataLen>BlockSize-32){
            packageRead++;
            size=-3;
            return 0;
        }
        char * body=(m_pShmAddr+index*BlockSize+32);

        uint32_t crc=crc16((uint8_t*)body,dataLen);
        if(crc!=dataCRC){
            packageRead++;
            size=-4;
            return 0;
        }

        data=string(body,dataLen);
        size=dataLen;

        packageRead++;
        return 0;
    }
    int data_len = 0;
    int msg_num = -1;
    int rc = 0;
    while (true) {
        sem_wait(m_semr);
        int num = *(int *) m_pShmAddr;
        data_len = *(int *) (m_pShmAddr + sizeof(int));
        uint32_t dataCRC = *(uint32_t *) (m_pShmAddr + sizeof(int)*2);
        if (msg_num != num) {//消息更改，将前面接收的置空
            if (msg_num >= 0) {
                //cout<<"ShareMemory::Pop data error"<<endl;
            }
            msg_num = num;
            data.clear();
            data.shrink_to_fit();
            data = "";
        }


        string temp = m_pShmAddr + sizeof(int) * 2 + sizeof(uint32_t);
        uint32_t crc=crc16((uint8_t*)(temp.c_str()),temp.size());
        if(crc!=dataCRC){
            cout<<"CRC check error. dataCRC:"<<dataCRC<<" crc:"<<crc<<endl;
            rc = 1;
        }

        data += temp;
        sem_post(m_semw);
        if (data_len <= data.length()) {
            break;
        }
    }
    size = data_len;
    //cout<<"ShareMemory::Pop end m_iShmFileId:"<<m_iShmFileId<<" size:"<<size<<endl;
    return rc;
}

int ShareMemory::Clear(int addr_offset, int size) {
    if (addr_offset < 0) {// clear all
        memset(m_pShmAddr, 0, m_iShmSize);
    } else {
        memset(m_pShmAddr + addr_offset, 0, size);
    }
    return 0;
}

int ShareMemory::Close() {
    if (m_pShmAddr != nullptr) {
        if (shmdt(m_pShmAddr) == 0) {
            return 0;
        }
    }

    return -1;
}

int ShareMemory::Remove() {
    if (shmctl(m_iShmId, IPC_RMID, nullptr) < 0) {
        return -1;
    }

    return 0;
}

int ShareMemory::AddRemotePort(int remote_port) {
    //检查是否已存在
    if (m_vctRemoteRSem.find(remote_port) != m_vctRemoteRSem.end()) {
        return 0;
    }
    string temp = "shm_" + to_string(remote_port) + "_r";
    sem_t * temp_sem = sem_open(temp.c_str(), O_CREAT | O_RDWR, 0666, 0);
    if (temp_sem == SEM_FAILED) {
        cout<<"AddRemotePort sem_open m_semr error:"<<temp.c_str()<<endl;
        return -1;
    }
    m_vctRemoteRSem[remote_port] = temp_sem;
    return 0;
}

int ShareMemory::SetListenPort(int listen_port) {
    if (m_semr != nullptr) {
        return 0;
    }
    string temp = "shm_" + to_string(listen_port) + "_r";
    m_semr = sem_open(temp.c_str(), O_CREAT | O_RDWR, 0666, 0);
    if (m_semr == SEM_FAILED) {
        cout<<"SetListenPort sem_open m_semr error:"<<temp.c_str()<<endl;
        return -1;
    }
    return 0;
}

int ShareMemory::SetThreshold(int threshold_size, int threshold_time) {
    return 0;
}



