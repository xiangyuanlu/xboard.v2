#pragma once

#include <linux/ioctl.h>
#include <linux/types.h>

#include <string>
#include <tuple>
#define TAIO_IOCTL_BASE 'A'

#define SET_ALARM_LED_STA _IOWR(TAIO_IOCTL_BASE, 0, int)
#define SET_STATUS_LED_STA _IOWR(TAIO_IOCTL_BASE, 1, int)
#define SET_GPIO_PRSNT_STA _IOWR(TAIO_IOCTL_BASE, 2, int)
#define SET_DO1_STA _IOWR(TAIO_IOCTL_BASE, 3, int)
#define SET_DO2_STA _IOWR(TAIO_IOCTL_BASE, 4, int)
#define GET_ALARM_LED_STA _IOWR(TAIO_IOCTL_BASE, 5, int)
#define GET_STATUS_LED_STA _IOWR(TAIO_IOCTL_BASE, 6, int)
#define GET_GPIO_PRSNT_STA _IOWR(TAIO_IOCTL_BASE, 7, int)
#define GET_DO1_STA _IOR(TAIO_IOCTL_BASE, 8, int)
#define GET_DO2_STA _IOR(TAIO_IOCTL_BASE, 9, int)
#define GET_DI1_STA _IOR(TAIO_IOCTL_BASE, 10, int)
#define GET_DI2_STA _IOR(TAIO_IOCTL_BASE, 11, int)
#define GET_DI3_STA _IOR(TAIO_IOCTL_BASE, 12, int)
#define GET_DI4_STA _IOR(TAIO_IOCTL_BASE, 13, int)
#define GET_DI5_STA _IOR(TAIO_IOCTL_BASE, 14, int)
#define GET_DI6_STA _IOR(TAIO_IOCTL_BASE, 15, int)
#define GET_DI7_STA _IOR(TAIO_IOCTL_BASE, 16, int)
#define GET_DI8_STA _IOR(TAIO_IOCTL_BASE, 17, int)
// DC-IN detect pin status
#define GET_DC1_STA _IOR(TAIO_IOCTL_BASE, 18, int)
#define GET_DC2_STA _IOR(TAIO_IOCTL_BASE, 19, int)
#define SET_UART1_232_STA _IOR(TAIO_IOCTL_BASE, 20, int)
#define SET_UART2_232_STA _IOR(TAIO_IOCTL_BASE, 21, int)
#define GET_UART1_232_STA _IOR(TAIO_IOCTL_BASE, 22, int)
#define GET_UART2_232_STA _IOR(TAIO_IOCTL_BASE, 23, int)

class IOUtils {
 public:
  static std::pair<int, int> GetIO(const std::string path);
  static int SetIO(const std::string path, int value);

  /**
   * @brief 获取雷电A IO数值
   *
   * @param path 设备文件对应的路经
   * @param channel 通道号
   * @return std::pair<int, int> errcode & value
   */
  static std::pair<int, int> GetThunderAIO(const std::string path, const std::string channel);
  static int SetThunderAIO(const std::string path, const std::string channel, int value);

  static std::pair<int, float> GetRBC02AV(const std::string& path, const std::string& channel);

  /**
   * @brief 获取彩绘C 设备的电流和电压
   *
   * @param path 设备路径
   * @param channel 通道号
   * @param modePath 是处于电流模式还是电压模式 检测
   * @return std::pair<int, float>
   */
  static std::pair<int, float> GetRBCAV(const std::string& path, const std::string& channel,
                                        const std::string& modePath);
  /**
   * @brief 获取彩绘B 设备的电流和电压
   *
   * @param path
   * @param channel
   * @param modePath
   * @return std::pair<int, float>
   */
  static std::pair<int, float> GetRBBAV(const std::string& path, const std::string& channel,
                                        const std::string& modePath);

  static std::pair<int, float> GetBattery(const std::string& path, const std::string& channel,
                                          const std::string& modePath);
};