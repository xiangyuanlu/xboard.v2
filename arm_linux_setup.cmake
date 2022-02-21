# 目标系统
set(CMAKE_SYSTEM_NAME linux)

# 目标系统处理器
set(CMAKE_SYSTEM_PROCESSOR arm)

set(path /home/david/cross/gcc-arm-linux-gnueabihf/bin/)
set(prefix arm-linux-gnueabihf-)

# CC编译器
set(CMAKE_C_COMPILER ${path}${prefix}gcc)

# CXX编译器
set(CMAKE_CXX_COMPILER ${path}${prefix}g++)

