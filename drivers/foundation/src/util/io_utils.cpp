#include "io_utils.h"

#include <absl/strings/numbers.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <fstream>
#include <iostream>
#include <thread>

std::pair<int, int> IOUtils::GetIO(const std::string path) {
  int fd = ::open(path.c_str(), O_RDONLY);
  if (fd < 0) {
    return {-1, 0};
  }

  char buffer[64];

  int size = ::read(fd, buffer, 64);

  ::close(fd);
  if (size <= 0) {
    return {-2, 0};
  }
  int value;
  if (absl::SimpleAtoi(std::string_view(buffer, size), &value)) {
    return {0, value};
  }
  return {-3, 0};
}

int IOUtils::SetIO(const std::string path, int value) {
  int fd = ::open(path.c_str(), O_WRONLY);
  if (fd < 0) {
    return -1;
  }

  char buffer[1];
  buffer[0] = (value == 0) ? '0' : '1';

  int size = ::write(fd, buffer, 1);

  ::close(fd);
  if (size <= 0) {
    return -2;
  }
  return 0;
}

std::pair<int, int> IOUtils::GetThunderAIO(const std::string path,
                                           const std::string channelName) {
  int channel = 0;
  absl::SimpleAtoi(channelName, &channel);

  if (path == "/dev/thunderA-gpio") {    //内置板卡IO
    if (channel <= 0 || channel > 10) {  // channel 从 [1-10]
      return {-1, 0};
    }

    int fd = ::open(path.c_str(), O_RDWR);
    if (fd < 0) {
      return {-2, 0};
    }

    unsigned long IOReq[] = {
        SET_ALARM_LED_STA, GET_DI1_STA, GET_DI2_STA, GET_DI3_STA,
        GET_DI4_STA,       GET_DI5_STA, GET_DI6_STA, GET_DI7_STA,
        GET_DI8_STA,       GET_DO1_STA, GET_DO2_STA,
    };

    int value;
    int rc = ::ioctl(fd, IOReq[channel], &value);
    ::close(fd);

    if (rc != 0) {
      return {-3, 0};
    }
    return {0, value};
  } else {  //外置板卡IO

    if (channel < 0 || channel > 15) {  // channel 从 [0-15]
      return {-1, 0};
    }
    int fd = ::open(path.c_str(), O_RDWR);
    if (fd < 0) {
      return {-2, 0};
    }
    ::lseek(fd, channel, SEEK_SET);
    char value;
    int sz = ::read(fd, &value, 1);

    ::close(fd);

    if (sz <= 0) {
      return {-3, 0};
    }
    return {0, value};
  }
}
int IOUtils::SetThunderAIO(const std::string path,
                           const std::string channelName, int value) {
  int channel = 0;
  absl::SimpleAtoi(channelName, &channel);
  if (path == "/dev/thunderA-gpio") {
    if (channel < 9 || channel > 10) {  // channel 从 [9-10]
      return -1;
    }

    int fd = ::open(path.c_str(), O_RDWR);
    if (fd < 0) {
      return -2;
    }

    unsigned long IOReq[] = {
        SET_ALARM_LED_STA, GET_DI1_STA, GET_DI2_STA, GET_DI3_STA,
        GET_DI4_STA,       GET_DI5_STA, GET_DI6_STA, GET_DI7_STA,
        GET_DI8_STA,       SET_DO1_STA, SET_DO2_STA,
    };

    int rc = ::ioctl(fd, IOReq[channel], &value);
    ::close(fd);

    if (rc != 0) {
      return -3;
    }
    return 0;
  } else {                               //外置板卡IO
    if (channel < 12 || channel > 15) {  // channel 从 [12-15]
      return -1;
    }

    int fd = ::open(path.c_str(), O_RDWR);
    if (fd < 0) {
      return -2;
    }

    ::lseek(fd, channel, SEEK_SET);
    char valSetting = value;
    int sz = ::write(fd, &valSetting, 1);

    ::close(fd);

    if (sz <= 0) {
      return -3;
    }
    return 0;
  }
}

std::pair<int, float> IOUtils::GetRBC02AV(const std::string& path,
                                          const std::string& channelName) {
  auto [rcAV, AValue] = IOUtils::GetIO(path);

  if (rcAV == 0) {  //要自动判断是电压模式 还是电流模式
    int channel = 0;
    absl::SimpleAtoi(channelName, &channel);

    int AVMode = 0;  // 0是电压模式 ，1是电流模式
    switch (channel) {
      case 1: {
        auto [rc, value] = IOUtils::GetIO("/sys/class/gpio/gpio42/value");
        AVMode = (value == 0) ? 0 : 1;
      } break;
      case 2: {
        auto [rc, value] = IOUtils::GetIO("/sys/class/gpio/gpio43/value");
        AVMode = (value == 0) ? 0 : 1;
      } break;
      case 3: {
        auto [rc, value] = IOUtils::GetIO("/sys/class/gpio/gpio46/value");
        AVMode = (value == 0) ? 0 : 1;
      } break;

      case 4: {
        auto [rc, value] = IOUtils::GetIO("/sys/class/gpio/gpio47/value");
        AVMode = (value == 0) ? 0 : 1;
      } break;

      default:
        break;
    }

    float rate = (AVMode == 0)
                     ? (1.0f / (1 << 12) * 3.3f / 0.6173f)
                     : (1.0f / (1 << 12) * 3.3f / (0.6173f * 255) * 1000);

    return {0, rate * AValue};
  }

  return {-1, 0};
}

std::pair<int, float> IOUtils::GetRBCAV(const std::string& path,
                                        const std::string& channelTxt,
                                        const std::string& modePath) {
  int channel = 0;
  absl::SimpleAtoi(channelTxt, &channel);
  if (channel < 2 || channel > 9) {
    return {-1, 0};
  }

  std::ifstream adc(path);
  if (!adc) {
    return {-2, 0};  //打开设备失败
  }
  std::string line;
  for (int i = 1; std::getline(adc, line); i++) {
    if (i == channel) {
      int adVal;
      absl::SimpleAtoi(std::string_view(line.data() + 2), &adVal);
      auto [rc, mode] = GetIO(modePath);

      if (mode == 1) {  //电流模式

        return {0, adVal / 183.0f};
      }
      return {0, adVal / 720.0f};
    }
  }
  return {0, 0};
}

std::pair<int, float> IOUtils::GetRBBAV(const std::string& path,
                                        const std::string& channelTxt,
                                        const std::string& modePath) {
  int channel = 0;
  absl::SimpleAtoi(channelTxt, &channel);
  if (channel < 2 || channel > 9) {
    return {-1, 0};
  }

  std::ifstream adc(path);
  if (!adc) {
    return {-2, 0};  //打开设备失败
  }
  std::string line;
  for (int i = 1; std::getline(adc, line); i++) {
    if (i == channel) {
      int adVal;
      absl::SimpleAtoi(std::string_view(line.data() + 2), &adVal);
      auto [rc, mode] = GetIO(modePath);

      if (mode == 1) {  //电流模式

        return {0, adVal / 185.0f};
      }
      return {0, adVal / 720.0f};
    }
  }
  return {0, 0};
}

std::pair<int, float> IOUtils::GetBattery(const std::string& path,
                                          const std::string& channelTxt,
                                          const std::string& modePath) {
  int channel = 0;
  absl::SimpleAtoi(channelTxt, &channel);
  SetIO(modePath, channel);

  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  std::ifstream adc(path);
  if (!adc) {
    return {-1, 0};  //打开设备失败
  }
  std::string line;
  for (int i = 1; std::getline(adc, line); i++) {
    if (i == channel + 1) {
      int adVal;
      absl::SimpleAtoi(std::string_view(line.data() + 2), &adVal);

      return {0, adVal / 33.67f};
    }
  }
  return {-2, 0};
}