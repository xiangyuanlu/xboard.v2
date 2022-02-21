CC=/usr/local/sdk-xbm/bin/arm-xbrother-linux-gnueabi-gcc
CXX=/usr/local/sdk-xbm/bin/arm-xbrother-linux-gnueabi-g++
PLATFORM=OS_LINUX
PLATFORM_LDFLAGS=-pthread -L/home/xbrother/xboard.v2/third_party/handy
PLATFORM_LIBS= -lssl -lcrypto
PLATFORM_CCFLAGS=  -pthread -DOS_LINUX -DLITTLE_ENDIAN=255 -std=c++11 -I/home/xbrother/xboard.v2/third_party/handy
PLATFORM_CXXFLAGS=  -pthread -DOS_LINUX -DLITTLE_ENDIAN=255 -std=c++11 -I/home/xbrother/xboard.v2/third_party/handy
PLATFORM_SHARED_CFLAGS=-fPIC
PLATFORM_SHARED_EXT=so
PLATFORM_SHARED_LDFLAGS=-shared -Wl,-soname -Wl,
PLATFORM_SHARED_VERSIONED=true
HANDY_SOURCES=ssl/ssl-conn.cc
EXAMPLE_SOURCES=ssl/ssl-cli.cc ssl/ssl-svr.cc ssl/https-svr.cc
