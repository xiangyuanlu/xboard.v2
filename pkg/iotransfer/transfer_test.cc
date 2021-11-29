#include <gtest/gtest.h>
#include "transfer/utils.h"
#include "transfer/transfer.h"
#include <iostream>
#include <thread>
#include <chrono>

using namespace xbrother::transfer;
using namespace std;

/*
//串口通信测试
TEST(Transfer, ComTransferSend) {
    ITransfer *transfer =  CreateTransfer("transfer=ComTransfer;com=/dev/ttyS2;baudrate=9600;timeout=1000;addr=13;parity=None;databits=8;stopbits=1;flow_control=None");
    ASSERT_NE(nullptr, transfer);
    ASSERT_TRUE(transfer->Connect()>0);
    transfer->Flush();
    //01 04 00 00 00 02 71 cb
    unsigned char buf[8] ={0x01,0x04,0x00,0x00,0x00,0x02,0x71,0xcb};
    auto n = transfer->Send((const char*)buf,sizeof(buf));
    std::cout<<"send n:"<<n<<std::endl;
    char recvBuf[500]={};
    n = transfer->Recv(recvBuf, sizeof(recvBuf));
    std::cout<<"recv n:"<<n<<std::endl;
    if(n>0){
        for(int i=0;i< sizeof(recvBuf);i++){
            std::cout<<hex<<recvBuf[i];
        }
    }
}


TEST(Transfer, TcpTransferSend) {
  ITransfer *transfer =  CreateTransfer("transfer=TcpTransfer;ip=192.168.4.114;port=50001;timeout=10000;addr=01");
  auto stat = transfer->Connect();
  std::cout<<"stat:"<<stat<<std::endl;
  while(true){
      auto state = transfer->Flush();
      std::cout<<"state:"<<state<<std::endl;
      const char *msg = "hello";
      auto states = transfer->Send(msg,sizeof(msg));
      std::cout<<"send states:"<<states<<std::endl;
      this_thread::sleep_for(chrono::seconds(5));
  }
}
 */

int main(int argc, char* argv[]) {
    testing::InitGoogleTest(&argc, argv);
    ITransfer *transfer =  CreateTransfer("transfer=ComTransfer;com=/dev/ttyS1;baudrate=9600;timeout=6000;addr=13;parity=None;databits=8;stopbits=1;flow_control=None");
    transfer->Connect();
    while(true){
        transfer->Flush();
        //01 04 00 00 00 02 71 cb
        unsigned char buf[8] ={0x01,0x04,0x00,0x00,0x00,0x02,0x71,0xcb};
        auto n = transfer->Send((const char*)buf,sizeof(buf));
        std::cout<<"send n:"<<n<<std::endl;
        char recvBuf[9]={};
        n = transfer->Recv(recvBuf, sizeof(recvBuf));
        std::cout<<"recv n:"<<n<<std::endl;
        if(n>0){
            for(int i=0;i< sizeof(recvBuf);i++){
                std::cout<<hex<<recvBuf[i];
            }
        }
        this_thread::sleep_for(chrono::milliseconds(1));
    }
    //return RUN_ALL_TESTS();
    return 0;
}

