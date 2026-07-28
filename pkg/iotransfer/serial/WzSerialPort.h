
#ifndef _WZSERIALPORT_H
#define _WZSERIALPORT_H

#include <linux/serial.h>
#include <termios.h>

#include <string>
namespace xbrother {
namespace transfer {
class WzSerialPort {
  public:
  WzSerialPort(int timeout, const std::string &commName, int baudrate, int parity, const std::string &addr, int databit, int stopbit, int flow_control)
      : pHandle(-1),
        commName_(commName),
        baudrate_(baudrate),
        parity_(parity),
        addr_(addr),
        databit_(databit),
        stopbit_(stopbit),
        flow_control_(flow_control),
        timeout_(timeout),
        synchronizeflag(0),
        xonxoff_(false),
        rtscts_(false),
        rts_base_(0) {}

  ~WzSerialPort() {}
  // 打开串口,成功返回true，失败返回false
  // portname(串口名): 在Windows下是"COM1""COM2"等，在Linux下是"/dev/ttyS1"等
  // baudrate(波特率): 9600、19200、38400、43000、56000、57600、115200
  // parity(校验位): 0为无校验，1为奇校验，2为偶校验，3为标记校验（仅适用于windows)
  // databit(数据位): 4-8(windows),5-8(linux)，通常为8位
  // stopbit(停止位): 1为1位停止位，2为2位停止位,3为1.5位停止位
  // synchronizeflag(同步、异步,仅适用与windows): 0为异步，1为同步
  int open(char synchronizeflag = 1);
  int openOnly();
  //关闭串口，参数待定
  void close(const char *reason = "direct");

  // 唤醒正阻塞在 poll 上的采集线程：向 eventfd 写入一次，使 receive/send
  // 中的 poll 立即返回。看门狗检测到线程卡死时调用，用于安全打断阻塞，
  // 而不是从其它线程 close() 同一个 fd（close 在 Linux 上无法唤醒已阻塞的
  // poll，且存在 fd 复用竞态）。可被任意线程并发调用。
  void interrupt();


  bool isConnected() { return pHandle != -1; }

  void reset(std::string commName, int baudrate, int parity, std::string addr, int databit, int stopbit, int flow_control, int timeout);

  //刷新读缓冲区
  bool flushRreadBuffer();

  //发送数据或写数据，成功返回发送数据长度，失败返回0
  int send(const void *buf, int len);

  //接受数据或读数据，成功返回读取实际数据的长度，失败返回0
  int receive(void *buf, int maxlen);

  int receive(char *buf, size_t buf_len, int tmo_ms);

  int lastReceiveErrno() const { return last_receive_errno_; }
  bool isLastReceiveFatal() const { return last_receive_fatal_; }

  private:
  void clearLastReceiveError();
  void setLastReceiveError(int err);
  bool poll(int timeout, int mode);
  int pollv1(int timeout, int mode);
  // 排空 eventfd 计数（被 interrupt 唤醒后调用）
  void drainEventfd();

  //设置
  bool setRts(unsigned int dataSize);
  enum SelectMode
  {
    SELECT_READ = 1,
    SELECT_WRITE = 2,
    SELECT_ERROR = 4
  };
  typedef enum
  {
    fivebits = 5,
    sixbits = 6,
    sevenbits = 7,
    eightbits = 8
  } bytesize_t;

  /*!
   * Enumeration defines the possible parity types for the serial port.
   */
  typedef enum
  {
    parity_none = 0,
    parity_odd = 1,
    parity_even = 2,
    parity_mark = 3,
    parity_space = 4
  } parity_t;

  /*!
   * Enumeration defines the possible stopbit types for the serial port.
   */
  typedef enum
  {
    stopbits_one = 1,
    stopbits_two = 2,
    stopbits_one_point_five
  } stopbits_t;

  /*!
   * Enumeration defines the possible flowcontrol types for the serial port.
   */
  typedef enum
  {
    flowcontrol_none = 0,
    flowcontrol_software,
    flowcontrol_hardware
  } flowcontrol_t;
  //重新连接
  bool reconnection();
  void detachDeviceHandle();
  int pHandle;
  std::string commName_;  //串口名
  int baudrate_;          //波特率
  int parity_;            //校验位
  std::string addr_;      //串口地址
  int databit_;           //数据位
  int stopbit_;           //停止位
  int flow_control_;      //控制位
  int timeout_;           //超时时间
  char synchronizeflag;
  bool xonxoff_;
  struct serial_rs485 rs485conf;
  bool rtscts_;
  int rts_base_;
  int eventfd_ = -1;
  int dummyComLogCnt_ = 0;  // commName_=="dummyCom" 时累计 open 调用次数，用于日志降频
  int last_receive_errno_ = 0;
  bool last_receive_fatal_ = false;
};
}  // namespace transfer
}  // namespace xbrother

#endif
