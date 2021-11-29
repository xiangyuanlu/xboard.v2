//
// Created by chenjiachuan on 2019/7/1.
//

#include "com_transfer.h"
#include "lib/log/log.h"
#include "utils.h"

using namespace std;

 namespace xbrother{
     namespace transfer{
         ComTransfer::ComTransfer(const string &commName, int baudrate, int parity, const string &addr,
                                  int databit, int stopbit, int flow_control, int timeout):
                                  port_(timeout,commName,baudrate,parity,addr,databit,stopbit,flow_control){
                Debugf("comm transfer params info commName:%s,baudrate:%d,parity:%d,addr:%s,"
                       "databit:%d, stopbit:%d, flow_control:%d,timeout:%d",commName.c_str(),
                       baudrate,parity,addr.c_str(),databit,stopbit,flow_control,timeout);
         }
         int ComTransfer::Connect() {
            return port_.open();
         }
        int ComTransfer::Close() {
            port_.close();
        }
        int ComTransfer::Flush() {
             return port_.flushRreadBuffer();
         }
        int ComTransfer::Send(const char *buf, size_t len) {
            return port_.send(buf,len);
        }
        int ComTransfer::Recv(char *buf, size_t len) {
            return port_.receive(buf,len);
        }
        bool ComTransfer::IsConnected() {
              return port_.isConnected();
         }
         void ComTransfer::Reset(const std::string &param) {
             StrStrMap maps = SplitParams(param.c_str());
             // 根据transfer创建对应的实例
             auto pos_transfer = maps.find("transfer");
             if (pos_transfer == maps.end()) {
                 Errorf("reset param is error info:%s",param.c_str());
                 return;
             }
             string stopBit = maps["stopbits"];
             if(stopBit=="1.5"){
                 maps["stopbits"] = "3";
             }
             if(maps["parity"]=="None"){
                 maps["parity"] ="0";
             }else if(maps["parity"]=="Event"){
                 maps["parity"] = "2";
             }else if(maps["parity"]=="Odd"){
                 maps["parity"] = "1";
             }else if(maps["parity"]=="Mark"){
                 maps["parity"] = "3";
             }else if(maps["parity"]=="Space"){
                 maps["parity"]="4";
             }

             //"flow_control" value="None,RTS/CTS,XON/XOFF,DTR/DSR"
             string flow_con = maps["flow_control"];
             if((flow_con=="None") || (flow_con=="DTR/DSR")){
                 maps["flow_control"] ="0";
             }else if(flow_con=="RTS/CTS"){
                 maps["flow_control"] = "2";
             }else if(flow_con == "XON/XOFF"){
                 maps["flow_control"] = "1";
             }
             port_.reset(maps["com"],
                         stoi(maps["baudrate"]),
                         stoi(maps["parity"]),
                         maps["addr"],
                         stoi(maps["databits"]),
                         stoi(maps["stopbits"]),
                         stoi(maps["flow_control"]),
                         stoi(maps["timeout"]));
             return;
         }
     }
}