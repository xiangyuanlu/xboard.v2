# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

OPT ?= -Os -DNDEBUG
# (B) Debug mode, w/ full line-level debugging symbols
# OPT ?= -g2
# (C) Profiling mode: opt, but w/debugging symbols
# OPT ?= -O2 -g2 -DNDEBUG
$(shell CC="$(CC)" CXX="$(CXX)" TARGET_OS="$(TARGET_OS)" ./build_config 1>&2)
include config.mk

CFLAGS += -I. $(PLATFORM_CCFLAGS) $(OPT) $(PLATFORM_SHARED_CFLAGS)
CXXFLAGS += -I. $(PLATFORM_CXXFLAGS) $(OPT) $(PLATFORM_SHARED_CFLAGS)

LDFLAGS += $(PLATFORM_LDFLAGS) $(PLATFORM_SHARED_LDFLAGS)

HANDY_SOURCES += $(shell find handy -name '*.cc')
HANDY_OBJECTS = $(HANDY_SOURCES:.cc=.o)

LIBRARY = libhandy.so

TARGETS = $(LIBRARY)

default: $(TARGETS)

clean:
	-rm -f $(TARGETS)
	-rm -f */*.o

$(LIBRARY): $(HANDY_OBJECTS)
	rm -f $@
	$(CXX) -fPIC -shared -o $@ $(HANDY_OBJECTS)
	$(STRIP) $@

.cc.o:
	$(CXX) $(CXXFLAGS) -c $< -o $@

.c.o:
	$(CC) $(CFLAGS) -c $< -o $@

