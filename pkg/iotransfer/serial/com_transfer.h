//
// Created by chenjiachuan on 2019/7/1.
//

#ifndef XBOARD2_COM_TRANSFER_H
#define XBOARD2_COM_TRANSFER_H
#include <string>
#include "transfer.h"
#include "WzSerialPort.h"
namespace xbrother{
    namespace transfer{
        class ComTransfer : public ITransfer {
        public:
            ComTransfer(const std::string &commName,int baudrate,int parity,const std::string & addr,
                    int databit,int stopbit,int flow_control, int timeout = 1000);
            int Connect();
            int Close();
            int Flush(); //刷新socket/comm读缓存区
            int Send(const char* buf, size_t len);
            int Recv(char* buf, size_t len);
            bool IsConnected();
            void Reset(const std::string &param);
        private:
            WzSerialPort port_;
        };
    }
}
#endif //XBOARD2_COM_TRANSFER_H
