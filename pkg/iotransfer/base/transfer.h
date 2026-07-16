/*
 * @Description: 通信基础库，实现串口、TCP、UDP通信，采用工厂模式，根据传入的参数创建不同的通信实体
 * @Author: your name
 * @LastEditors: Please set LastEditors
 * @Date: 2019-04-29 16:40:31
 * @LastEditTime: 2019-06-12 17:02:57
 */

#pragma once

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "../macro.h"
#else
#include "pkg/iotransfer/macro.h"
#endif
#include <map>
#include <string>
#include <vector>
#include <atomic>

BEGIN_TRANSFER_NAMESPACE

// Send/Recv 共用的特殊返回码：socket 在调用过程中被 Close（或调用前已关闭），
// 上层应据此清空"基于该连接的累计重试次数"等连接级状态
static constexpr int kTransferSendClosed = -3;

// ITransfer，所有通信类的接口类，工厂方法返回
class ITransfer {
  public:
  ITransfer();

  virtual ~ITransfer();

  //清空读缓冲区
  virtual int Flush() = 0;
  /**
   * @description: 根据创建时传递的参数，创建连接
   * @return: 成功返回0，失败返回错误码
   */
  virtual int Connect() = 0;

  /**
   * @description: 销毁连接
   * @return: 成功返回0，失败返回错误码
   */
  virtual int Close() = 0;

  /**
   * @description: 向服务端发送数据
   * @param buf：待发送的缓冲区指针
   * @param len：待发送的数据长度
   *
   * @return: >0成功，-1 网络错误，-2超时，
   *         kTransferSendClosed(-3) socket 已被关闭（需重连，连接级计数应清零），
   *         对于连接错误，程序内部会自动重连
   */
  virtual int Send(const char* buf, size_t len) = 0;

  /**
   * @description: 从服务端接收数据
   * @param buf：用于存数据缓冲区指针
   * @param len：待接收的数据长度
   *
   * @return: 0成功，-1 网络错误，-2超时，对于连接错误，程序内部会自动重连
   */
  virtual int Recv(char* buf, size_t len) = 0;

  /**
   * @description: 从服务端接收数据
   * @param buf：用于存数据缓冲区指针
   * @param buf_len：buf的长度
   * @param tmo_ms：超时时间，单位ms
   *
   * @return: -1 网络错误， -2 网络超时，>0 :表示接收的长度
   */
  virtual int Recv(char* buf, size_t buf_len, int tmo_ms) = 0;

  //重置参数在连接
  virtual void Reset(const std::string& param) = 0;

  virtual bool IsConnected() = 0;

  virtual int SendWithParam(const std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param);
  virtual int RecvWithParam(std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param, int tmo_ms = 0);
};
#ifdef __cplusplus
extern "C" {
#endif

std::string GetTransferVersion();
/**
 * @description: 根据参数创建transfer对象
 * @param params：transfer中的字符串
 * @return:
 */
ITransfer* CreateTransfer(const char* params);

/**
 * @description: 根据参数创建transfer对象
 * @param ：ITransfer的指针，例如：transfer=TcpTransfer;ip=xx.xx.xx.xx;port=1024;timeout=1000
 */
void Destory(ITransfer* transfer);

#ifdef __cplusplus
}
#endif

END_TRANSFER_NAMESPACE
