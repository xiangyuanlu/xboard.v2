/*
 * @Description: 根据参数创建具体的通信方式
 * @Author: your name
 * @LastEditors: Please set LastEditors
 * @Date: 2019-05-11 18:51:51
 * @LastEditTime: 2019-06-12 17:03:47
 */

#include <map>
#include <string>
#include "macro.h"
#include "utils.h"
#include "transfer.h"
#include "tcp_transfer.h"
#include "com_transfer.h"
#include "udp_transfer.h"
#include "version.h"
#include "lib/log/log.h"
using namespace std;
using namespace xbrother;

BEGIN_TRANSFER_NAMESPACE

ITransfer::ITransfer() {
}

ITransfer::~ITransfer() {
}

ITransfer* CreateTransfer(const char* params) {
    ITransfer* ptr = nullptr;
    // 解析参数到MAP
    StrStrMap maps = SplitParams(params);
    // 根据transfer创建对应的实例
    auto pos_transfer = maps.find("transfer");
    if (pos_transfer == maps.end()) {
        return nullptr;
    }
    try {
        Debugf("create transfer params:%s",params);
        // 根据通信方式及参数创建具体的通信方式
        if (pos_transfer->second == "TcpTransfer") {
            Debugf("create com tcp transfer");
            ptr = new TcpTransfer(maps["ip"].c_str(), atoi(maps["port"].c_str()),
                    atoi(maps["timeout"].c_str()));
        }else if(pos_transfer->second == "ComTransfer"){
            //com端口通信的参数字符串
            //"transfer=ComTransfer;com=/dev/ttyUSB4;baudrate=9600;
            // addr=01;parity=None;databits=8;stopbits=1;flow_control=None;timeout=1000"
            Debugf("create com transfer");
            //
            string stopBit = maps["stopbits"];
            //stopbits" value="1,1.5,2"
            if(stopBit=="1.5"){
                maps["stopbits"] = "3";
            }

            //"parity" value="None:无校验,Even:偶校验,Odd:奇校验,Mark:1检验,Space:0检验"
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
            ptr = new ComTransfer(maps["com"],stoi(maps["baudrate"]),stoi(maps["parity"]),
                                 maps["addr"],
                                  stoi(maps["databits"]),
                                  stoi(maps["stopbits"]),
                                  stoi(maps["flow_control"]),
                                  stoi(maps["timeout"]));
        } else if (pos_transfer->second == "UdpTransfer") {
          Debugf("create com udp transfer");
          ptr = new UdpTransfer(maps["ip"].c_str(), atoi(maps["port"].c_str()),
                                atoi(maps["timeout"].c_str()));
        }
        return ptr;
    }catch (...){
        return nullptr;
    }
}

void Destory(ITransfer* transfer) {
    delete transfer;
}

std::string GetTransferVersion() {
  return kTransferVersion;
}

END_TRANSFER_NAMESPACE
