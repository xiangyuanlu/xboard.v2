
#include "WzSerialPort.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <cstdint>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <iostream>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "log/log.h"
#else
#include "pkg/util/log/log.h"
#endif

#include <poll.h>
#include <sys/ioctl.h>
#include <sys/eventfd.h>

#include <string>
#include <thread>
#include <chrono>
using namespace xbrother;
using namespace std;
namespace xbrother {
namespace transfer {

#if (__GNUC__ == 4 && __GNUC_MINOR__ == 3)

struct my_serial_rs485 {
  unsigned long flags;             /* RS485 feature flags */
#define SER_RS485_ENABLED (1 << 0) /* If enabled */
#define SER_RS485_RTS_ON_SEND   \
  (1 << 1) /* Logical level for \
RTS pin when                    \
sending */
#define SER_RS485_RTS_AFTER_SEND \
  (1 << 2) /* Logical level for  \
RTS pin after sent*/
#define SER_RS485_RX_DURING_TX (1 << 4)
  unsigned long delay_rts_before_send; /* Delay before send (milliseconds) */
  unsigned long delay_rts_after_send;  /* Delay after send (milliseconds) */
  int rts_gpio;
  unsigned long padding[5]; /* Memory is cheap, new structs
   are a royal PITA .. */
};
#endif
int WzSerialPort::openOnly() {
  string portName = commName_;
  Debug("openOnly com:{} ", portName);
  pHandle = -1;
  if (portName == "dummyCom") {
    dummyComLogCnt_++;
    //首次必打，之后每 1000 次再打一条，避免采集线程把 log 刷爆；
    //配上 addr/baudrate 作为指纹，便于反查是哪台设备 com 字段缺失
    if (dummyComLogCnt_ == 1 || dummyComLogCnt_ % 10000 == 0) {
      Error("transfer lack of com! addr:{} baudrate:{} count:{}", addr_, baudrate_, dummyComLogCnt_);
    }
    return -1;
  }
  //已无阻塞方式打開
  pHandle = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
  if (pHandle == -1) {
    Error("{} open failed , may be you need 'sudo' permission.", portName);
    return pHandle;
  }
  eventfd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (eventfd_ == -1) {
    Error("Failed to create eventfd: {}", strerror(errno));
  }
  return pHandle;
}

void WzSerialPort::clearLastReceiveError() {
  last_receive_errno_ = 0;
  last_receive_fatal_ = false;
}

void WzSerialPort::setLastReceiveError(int err) {
  last_receive_errno_ = err;
  last_receive_fatal_ = (err == EIO || err == ENODEV || err == EBADF);
}

int WzSerialPort::open(char synchronizeflag) {
  string portName = commName_;
  Debug("open com:{}", portName);
  pHandle = -1;
  if (portName == "dummyCom") {
    dummyComLogCnt_++;
    //首次必打，之后每 1000 次再打一条，避免采集线程把 log 刷爆；
    //配上 addr/baudrate 作为指纹，便于反查是哪台设备 com 字段缺失
    if (dummyComLogCnt_ == 1 || dummyComLogCnt_ % 10000 == 0) {
      Error("transfer lack of com! addr:{} baudrate:{} count:{}", addr_, baudrate_, dummyComLogCnt_);
    }
    return -1;
  }
  //已无阻塞方式打開
  pHandle = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
  if (pHandle == -1) {
    Error("WzSerialPort::open failed com:{} errno:{} {}", portName, errno, strerror(errno));
    return pHandle;
  }
  struct termios options;  // The options for the file descriptor
  if (tcgetattr(pHandle, &options) == -1) {
    Error("WzSerialPort::open tcgetattr failed com:{} fd:{} errno:{} {}", portName, pHandle, errno, strerror(errno));
    close("open tcgetattr failed");
    return -1;
  }

  eventfd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (eventfd_ == -1) {
    Error("Failed to create eventfd: {}", strerror(errno));
  }

  // set up raw mode / no echo / binary
  cfmakeraw(&options); /*see man page */
  // TODO
  options.c_cflag |= (tcflag_t)(CLOCAL | CREAD);
  options.c_lflag &= (tcflag_t) ~(ICANON | ECHO | ECHOE | ECHOK | ECHONL | ISIG | IEXTEN);  //|ECHOPRT
  options.c_oflag &= (tcflag_t) ~(OPOST);
  options.c_iflag &= (tcflag_t) ~(INLCR | IGNCR | ICRNL | IGNBRK);
#ifdef IUCLC
  options.c_iflag &= (tcflag_t)~IUCLC;
#endif
#ifdef PARMRK
  options.c_iflag &= (tcflag_t)~PARMRK;
#endif
  // setup baud rate
  bool custom_baud = false;
  speed_t baud;
  switch (baudrate_) {
#ifdef B0
    case 0:
      baud = B0;
      break;
#endif
#ifdef B50
    case 50:
      baud = B50;
      break;
#endif
#ifdef B75
    case 75:
      baud = B75;
      break;
#endif
#ifdef B110
    case 110:
      baud = B110;
      break;
#endif
#ifdef B134
    case 134:
      baud = B134;
      break;
#endif
#ifdef B150
    case 150:
      baud = B150;
      break;
#endif
#ifdef B200
    case 200:
      baud = B200;
      break;
#endif
#ifdef B300
    case 300:
      baud = B300;
      break;
#endif
#ifdef B600
    case 600:
      baud = B600;
      break;
#endif
#ifdef B1200
    case 1200:
      baud = B1200;
      break;
#endif
#ifdef B1800
    case 1800:
      baud = B1800;
      break;
#endif
#ifdef B2400
    case 2400:
      baud = B2400;
      break;
#endif
#ifdef B4800
    case 4800:
      baud = B4800;
      break;
#endif
#ifdef B7200
    case 7200:
      baud = B7200;
      break;
#endif
#ifdef B9600
    case 9600:
      baud = B9600;
      break;
#endif
#ifdef B14400
    case 14400:
      baud = B14400;
      break;
#endif
#ifdef B19200
    case 19200:
      baud = B19200;
      break;
#endif
#ifdef B28800
    case 28800:
      baud = B28800;
      break;
#endif
#ifdef B57600
    case 57600:
      baud = B57600;
      break;
#endif
#ifdef B76800
    case 76800:
      baud = B76800;
      break;
#endif
#ifdef B38400
    case 38400:
      baud = B38400;
      break;
#endif
#ifdef B115200
    case 115200:
      baud = B115200;
      break;
#endif
#ifdef B128000
    case 128000:
      baud = B128000;
      break;
#endif
#ifdef B153600
    case 153600:
      baud = B153600;
      break;
#endif
#ifdef B230400
    case 230400:
      baud = B230400;
      break;
#endif
#ifdef B256000
    case 256000:
      baud = B256000;
      break;
#endif
#ifdef B460800
    case 460800:
      baud = B460800;
      break;
#endif
#ifdef B500000
    case 500000:
      baud = B500000;
      break;
#endif
#ifdef B576000
    case 576000:
      baud = B576000;
      break;
#endif
#ifdef B921600
    case 921600:
      baud = B921600;
      break;
#endif
#ifdef B1000000
    case 1000000:
      baud = B1000000;
      break;
#endif
#ifdef B1152000
    case 1152000:
      baud = B1152000;
      break;
#endif
#ifdef B1500000
    case 1500000:
      baud = B1500000;
      break;
#endif
#ifdef B2000000
    case 2000000:
      baud = B2000000;
      break;
#endif
#ifdef B2500000
    case 2500000:
      baud = B2500000;
      break;
#endif
#ifdef B3000000
    case 3000000:
      baud = B3000000;
      break;
#endif
#ifdef B3500000
    case 3500000:
      baud = B3500000;
      break;
#endif
#ifdef B4000000
    case 4000000:
      baud = B4000000;
      break;
#endif
    default:
      custom_baud = true;
      // TODO
      struct serial_struct ser;

      if (-1 == ioctl(pHandle, TIOCGSERIAL, &ser)) {
        close("open TIOCGSERIAL failed");
        return -1;
      }

      // set custom divisor
      ser.custom_divisor = ser.baud_base / static_cast<int>(baudrate_);
      // update flags
      ser.flags &= ~ASYNC_SPD_MASK;
      ser.flags |= ASYNC_SPD_CUST;

      if (-1 == ioctl(pHandle, TIOCSSERIAL, &ser)) {
        close("open TIOCSSERIAL failed");
        return -1;
      }
  }
  if (custom_baud == false) {
    ::cfsetispeed(&options, baud);
    ::cfsetospeed(&options, baud);
  }
  // setup char len
  // TODO
  options.c_cflag &= (tcflag_t)~CSIZE;
  if (databit_ == eightbits)
    options.c_cflag |= CS8;
  else if (databit_ == sevenbits)
    options.c_cflag |= CS7;
  else if (databit_ == sixbits)
    options.c_cflag |= CS6;
  else if (databit_ == fivebits)
    options.c_cflag |= CS5;
  else {
    close("open invalid databit");
    Error("param databit invalid stop bit value:{}", databit_);
    return -1;
  }
  // setup stopbits
  if (stopbit_ == stopbits_one)
    options.c_cflag &= (tcflag_t) ~(CSTOPB);
  else if (stopbit_ == stopbits_one_point_five)
    // ONE POINT FIVE same as TWO.. there is no POSIX support for 1.5
    options.c_cflag |= (CSTOPB);
  else if (stopbit_ == stopbits_two)
    options.c_cflag |= (CSTOPB);
  else {
    close("open invalid stopbits");
    Error("param stopbits invalid value:{}", stopbit_);
    return -1;
  }
  options.c_cflag &= ~PARENB;
  // setup parity
  options.c_iflag &= (tcflag_t) ~(INPCK | ISTRIP);
  if (parity_ == parity_none) {
    options.c_cflag &= (tcflag_t) ~(PARENB | PARODD);
  } else if (parity_ == parity_even) {
    options.c_cflag &= (tcflag_t) ~(PARODD);
    options.c_cflag |= (PARENB);
  } else if (parity_ == parity_odd) {
    options.c_cflag |= (PARENB | PARODD);
  }
#ifdef CMSPAR
  else if (parity_ == parity_mark) {
    options.c_cflag |= (PARENB | CMSPAR | PARODD);
  } else if (parity_ == parity_space) {
    options.c_cflag |= (PARENB | CMSPAR);
    options.c_cflag &= (tcflag_t) ~(PARODD);
  }
#else
  // CMSPAR is not defined on OSX. So do not support mark or space parity.
  else if (parity_ == parity_mark || parity_ == parity_space) {
    throw invalid_argument("OS does not support mark or space parity");
  }
#endif  // ifdef CMSPAR
  else {
    close("open invalid parity");
    Error("param parity invalid value:{}", parity_);
    return -1;
  }
  if (flow_control_ == flowcontrol_none) {
    xonxoff_ = false;
    rtscts_ = false;
  }
  if (flow_control_ == flowcontrol_software) {
    xonxoff_ = true;
    rtscts_ = false;
  }
  if (flow_control_ == flowcontrol_hardware) {
    xonxoff_ = false;
    rtscts_ = true;
  }
  // xonxoff
#ifdef IXANY
  if (xonxoff_)
    options.c_iflag |= (IXON | IXOFF);  //|IXANY)
  else
    options.c_iflag &= (tcflag_t) ~(IXON | IXOFF | IXANY);
#else
  if (xonxoff_)
    options.c_iflag |= (IXON | IXOFF);
  else
    options.c_iflag &= (tcflag_t) ~(IXON | IXOFF);
#endif
    // rtscts
#ifdef CRTSCTS
  if (rtscts_)
    options.c_cflag |= (CRTSCTS);
  else
    options.c_cflag &= (unsigned long)~(CRTSCTS);
#elif defined CNEW_RTSCTS
  if (rtscts_)
    options.c_cflag |= (CNEW_RTSCTS);
  else
    options.c_cflag &= (unsigned long)~(CNEW_RTSCTS);
#else
#error "OS Support seems wrong."
#endif

  // http://www.unixwiz.net/techtips/termios-vmin-vtime.html
  // this basically sets the read call up to be a polling read,
  // but we are using select to ensure there is data available
  // to read before each call, so we should never needlessly poll
  options.c_cc[VMIN] = 0;
  options.c_cc[VTIME] = 0;

  tcflush(pHandle, TCIFLUSH);
  tcsetattr(pHandle, TCSANOW, &options);  // avoid TCSADRAIN D-state hang on USB-serial
  // activate settings
  // TODO
  //::tcsetattr (pHandle, TCSANOW, &options);
  /*
  // Update byte_time_ based on the new settings.
  uint32_t bit_time_ns = 1e9 / baudrate_;
  byte_time_ns_ = bit_time_ns * (1 + bytesize_ + parity_ + stopbits_);
  // Compensate for the stopbits_one_point_five enum being equal to int 3,
  // and not 1.5.
  if (stopbits_ == stopbits_one_point_five) {
      byte_time_ns_ += ((1.5 - stopbits_one_point_five) * bit_time_ns);
  }
   */
#ifndef DELAY_RTS_X
  Debug("{} open sucess", portName);
  return pHandle;
#endif
#if (__GNUC__ == 4 && __GNUC_MINOR__ == 3)
  struct my_serial_rs485 rs485conf;
  struct my_serial_rs485 rs485conf_bak;
#else
  // struct serial_rs485 rs485conf;
  struct serial_rs485
      rs485conf_bak;  // NOSONAR
#endif
  if (ioctl(pHandle, TIOCGRS485, &rs485conf) < 0) {
    close("open TIOCGRS485 failed before set");
    return -1;
  }
  // rs485conf.delay_rts_after_send = 10; //10;
  if (stopbit_ == stopbits_one_point_five) {
    rts_base_ = (1e6 * (1 + databit_ + parity_ + 1.5)) / baudrate_;
  } else {
    rts_base_ = (1e6 * (1 + databit_ + parity_ + stopbit_)) / baudrate_;
  }

  rs485conf.delay_rts_after_send = 0;  // 10;
  rs485conf.delay_rts_before_send = 0;
  if (ioctl(pHandle, TIOCSRS485, &rs485conf) < 0) {
    close("open TIOCSRS485 failed");
    return -1;
  }
  if (ioctl(pHandle, TIOCGRS485, &rs485conf_bak) < 0) {
    close("open TIOCGRS485 failed after set");
    return -1;
  }
  Debug("{} open sucess", portName);
  return pHandle;
}
//重新连接
bool WzSerialPort::reconnection() {
  if (pHandle != -1) {
    return true;
  }
  if (open() == -1) {
    Error("WzSerialPort::reconnection failed com:{}", commName_);
    return false;
  }
  return true;
}

void WzSerialPort::close(const char *reason) {
  if (pHandle >= 0) {
    Error("WzSerialPort::close reason:{} com:{} fd:{} eventfd:{}", reason, commName_, pHandle, eventfd_);
    pHandle = -1;  // detach fd; ::close() can hang in CH9344 driver D-state
  } else if (eventfd_ != -1) {
    Error("WzSerialPort::close reason:{} com:{} fd:{} eventfd:{}", reason, commName_, pHandle, eventfd_);
  }
  if (eventfd_ != -1) {
    ::close(eventfd_);
    eventfd_ = -1;
  }
}

void WzSerialPort::interrupt() {
  int efd = eventfd_;
  if (efd == -1) return;
  uint64_t one = 1;
  // eventfd 自带计数语义且线程安全，可从看门狗线程安全地唤醒采集线程的 poll。
  ssize_t n = ::write(efd, &one, sizeof(one));
  if (n != sizeof(one)) {
    Debug("WzSerialPort interrupt write eventfd failed, fd:{}, errno:{}", efd, errno);
  }
}

// 排空 eventfd 的计数，避免一次中断后续 poll 持续立即返回造成忙循环。
void WzSerialPort::drainEventfd() {
  if (eventfd_ == -1) return;
  uint64_t cnt = 0;
  while (::read(eventfd_, &cnt, sizeof(cnt)) == static_cast<ssize_t>(sizeof(cnt))) {
  }
}

void WzSerialPort::detachDeviceHandle() {
  if (pHandle >= 0) {
    Error("detach serial handle without close, com:{} fd:{}", commName_, pHandle);
    pHandle = -1;
  }
  if (eventfd_ != -1) {
    ::close(eventfd_);
    eventfd_ = -1;
  }
}
bool WzSerialPort::poll(int timeout, int mode) {
  pollfd pollBuf[2];
  memset(pollBuf, 0, sizeof(pollBuf));
  pollBuf[0].fd = pHandle;
  if (mode & WzSerialPort::SELECT_READ) pollBuf[0].events |= POLLIN;
  if (mode & WzSerialPort::SELECT_WRITE) pollBuf[0].events |= POLLOUT;
  nfds_t nfds = 1;
  if (eventfd_ != -1) {
    pollBuf[1].fd = eventfd_;
    pollBuf[1].events = POLLIN;
    nfds = 2;
  }
  int rc;
  do {
    rc = ::poll(pollBuf, nfds, timeout);
  } while ((rc < 0) && (errno == EINTR));
  // 被看门狗中断：排空 eventfd 并按"无数据"返回，使上层尽快退出阻塞。
  if (rc > 0 && nfds == 2 && (pollBuf[1].revents & POLLIN)) {
    drainEventfd();
    Debug("WzSerialPort send poll interrupted by watchdog, com:{}", commName_);
    return false;
  }

  if (rc == 0) {
    if (mode & WzSerialPort::SELECT_READ) {
      Debug("########## read poll time out :{}", timeout_);
    } else {
      Debug("########## write poll time out :{}", timeout_);
    }
  }
  return rc > 0;
}

int WzSerialPort::pollv1(int timeout, int mode) {
  pollfd pollBuf[2];
  memset(pollBuf, 0, sizeof(pollBuf));
  pollBuf[0].fd = pHandle;
  if (mode & WzSerialPort::SELECT_READ) pollBuf[0].events |= POLLIN;
  if (mode & WzSerialPort::SELECT_WRITE) pollBuf[0].events |= POLLOUT;
  nfds_t nfds = 1;
  if (eventfd_ != -1) {
    pollBuf[1].fd = eventfd_;
    pollBuf[1].events = POLLIN;
    nfds = 2;
  }
  int rc = ::poll(pollBuf, nfds, timeout);
  // 被看门狗中断：排空 eventfd 并按"无数据"(0)返回，让 receive 尽快返回，
  // 采集线程回到主循环检查退出/并发标志，从而被唤醒而非永久卡死。
  if (rc > 0 && nfds == 2 && (pollBuf[1].revents & POLLIN)) {
    drainEventfd();
    Debug("WzSerialPort recv poll interrupted by watchdog, com:{}", commName_);
    return 0;
  }
  return rc;

}

//刷新读的缓冲区
bool WzSerialPort::flushRreadBuffer() {
  char buf[128];
  if (!reconnection()) {
    return false;
  }
  //清空串口IO缓存区
  tcflush(pHandle, TCIOFLUSH);

  //清空串口设备文件缓冲区
  ssize_t n = read(pHandle, buf, sizeof(buf));
  while (n > 0) {
    n = read(pHandle, buf, sizeof(buf));
  }

  return true;
}

bool WzSerialPort::setRts(unsigned int dataSize) {
  // TODO按新硬件串口例子增加
  if (dataSize < 13) {
    rs485conf.delay_rts_after_send = 1 + rts_base_ * dataSize / 1000;
  } else {
    rs485conf.delay_rts_after_send = 1 + rts_base_ * ((dataSize - 1) % 12 + 2) / 1000;
  }
  rs485conf.delay_rts_before_send = 1;

  if (ioctl(pHandle, TIOCSRS485, &rs485conf) < 0) {
    Error("ioctl TIOCSRS485 error.");
    return false;
  }
  return true;
}

//超时读
int WzSerialPort::send(const void *buf, int len) {
  int sendCount = 0;
  if(0 == len){
    return sendCount;
  }
  //重新连接
  if (!reconnection()) {
    return -1;
  }
  const char *buffer = (char *)buf;
  ssize_t length = len;
  // step 1先写一次
#ifdef DELAY_RTS_X
  if (!setRts(len)) {
    return 0;
  }
#endif
  ssize_t writeN = write(pHandle, buffer, length);
  if (writeN < 0 && errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK && errno != ETIME) {
    int writeErrno = errno;
    Error("write data com:{} writelen:{} errno:{} close serial", commName_, writeN, writeErrno);
    close("send first write fatal");
    return -1;
  }
  if (writeN > 0) {
    if (writeN == len) {
      // Debug("write send size:{}", writeN);
      return writeN;
    }
    buffer += writeN;
    length -= writeN;
  }
  //没有写满长度在通过timeout一次
  ssize_t tmp;
  while ((length > 0) && poll(timeout_, WzSerialPort::SELECT_WRITE)) {
    if ((tmp = write(pHandle, buffer, length)) <= 0) {
      if (tmp < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK || errno == ETIME)) {
        tmp = 0;
      } else if (tmp < 0) {
        int writeErrno = errno;
        Error("write data com:{} writelen:{} errno:{} close serial", commName_, tmp, writeErrno);
        close("send retry write fatal");
        return -1;
      }
    }
    length -= tmp;
    buffer += tmp;
  }
  sendCount = len - length;
  Debug("write byte size:{}", sendCount);
  return sendCount;
}

void WzSerialPort::reset(std::string commName, int baudrate, int parity, std::string addr, int databit, int stopbit, int flow_control, int timeout) {
  timeout_ = timeout;
  commName_ = commName;
  baudrate_ = baudrate;
  parity_ = parity;
  addr_ = addr;
  databit_ = databit;
  stopbit_ = stopbit;
  flow_control_ = flow_control;
  if (pHandle != -1) {
    close("reset reopen");
    open();
    return;
  }
  if (pHandle == -1) {
    open();
  }
}

int WzSerialPort::receive(void *buf, int maxlen) {
  clearLastReceiveError();
  if (!reconnection()) {
    setLastReceiveError(errno);
    return -1;
  }
  char *tmpBuf = (char *)buf;
  int len = maxlen;
  // step 1先读一次
  ssize_t readN = read(pHandle, tmpBuf, len);
  int nRead = 0;
  if (readN < 0) {
    if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK || errno == ETIME) {
      readN = 0;
    } else {
      setLastReceiveError(errno);
      return -1;
    }
  }
  if (readN > 0) {
    Debug("read data state:{}", readN);
    if (maxlen == readN) {
      return readN;
    }
    len -= readN;
    tmpBuf += readN;
    nRead += readN;
  }
  while (len && poll(timeout_, WzSerialPort::SELECT_READ)) {
    ssize_t receiveCount = read(pHandle, tmpBuf, len);
    Debug("read data state:{}", receiveCount);
    if (receiveCount <= 0) {
      if (receiveCount < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK || errno == ETIME)) {
        receiveCount = 0;
      } else {
        if (receiveCount < 0) {
          setLastReceiveError(errno);
          return -1;
        }
        return nRead;
      }
    }
    len -= receiveCount;
    nRead += receiveCount;
    tmpBuf += receiveCount;
  }
  Debug("read byte size:{}", nRead);
  return nRead;
}
// <=0 break
int WzSerialPort::receive(char *buf, size_t buf_len, int tmo_ms) {
  clearLastReceiveError();
  if(nullptr == buf){
    struct pollfd pfds[1];
    int nfds = 1;
    int rc = 0;
    // Defensive sanity check on tmo_ms: callers can pass a garbage value
    // (e.g. a uint64_t elapsed interval that underflowed and was truncated
    // to a large negative int after a wall-clock jump). Such values used
    // to make `::poll(.., .., timeout_ - tmo_ms)` block for ~15 days and
    // permanently freeze the owning collect thread. Clamp to [0, timeout_].
    if (tmo_ms < 0) tmo_ms = 0;
    if (tmo_ms > timeout_) tmo_ms = timeout_;
    int remain_ms = timeout_ - tmo_ms;

    // 监听 eventfd (用于中断)
    if (remain_ms > 0 && eventfd_ != -1) {
      pfds[0].fd = eventfd_;
      pfds[0].events = POLLIN;
      pfds[0].revents = 0;
      nfds = 1;
      rc = ::poll(pfds, nfds, remain_ms);
      // 被看门狗 interrupt 唤醒：排空计数，避免后续 poll 持续立即返回。
      if (rc > 0 && (pfds[0].revents & POLLIN)) {
        drainEventfd();
        Debug("WzSerialPort inter-cmd wait interrupted by watchdog, com:{}", commName_);
      }

    }
    return rc;
  }

  if (!reconnection()) {
    setLastReceiveError(errno);
    return -1;
  }

  int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;
  int pret = pollv1(tmo_effect, WzSerialPort::SELECT_READ);
  if(pret <= 0){
    // Error("read data com:{}  poll ret:{} tmo_effect:{} timeout_:{}", commName_, pret, tmo_effect, timeout_);
    return pret;
  }

  ssize_t readN = read(pHandle, buf, buf_len);
  if (readN > 0) {
    // Debug("read data com:{}  readlen:{}", commName_, readN);
    return readN;
  }

  if(-1 == readN && (ETIME == errno|| EAGAIN == errno || EWOULDBLOCK == errno || EINTR == errno)){
    Debug("read data may timeout com:{}  readlen:{}  errno:{}", commName_, readN, errno);
    return 0;
  }

  setLastReceiveError(errno);
  Error("read data com:{}  readlen:{}  errno:{} fatal:{}", commName_, readN, errno, last_receive_fatal_);

  return -1;
}

// int WzSerialPort::receive(char *buf, size_t buf_len, int tmo_ms) {
//   if (!reconnection()) {
//     return -1;
//   }
//   // step 1先读一次， 读到数据就返回
//   ssize_t readN = read(pHandle, buf, buf_len);
//   if (readN > 0) {
//     Debugf("read data state:%X", readN);
//     return readN;
//   }
//   int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;
//   //无数据，poll等待超时
//   int poll_ret = poll(tmo_effect, WzSerialPort::SELECT_READ);
//   //如果poll出错
//   if (-1 == poll_ret) {
//     return -1;
//   }
//   //超时
//   if (0 == poll_ret) {
//     return -2;
//   }
//   // timeout过期前有数据到来，或者超时结束，再读一次
//   return readN = read(pHandle, buf, buf_len);
// }
}  // namespace transfer
}  // namespace xbrother
