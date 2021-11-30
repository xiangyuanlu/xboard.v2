CROSS	= arm-none-linux-gnueabi
CC      = $(CROSS)-gcc
CXX     = $(CROSS)-g++
CFLAGS  = -g -Wall -O2

LINK    = g++
LDFLAGS = 

AR		= $(CROSS)-ar
ARFLAGS = crusv

SHFLAGS	= -fPIC -shared

MAINPATH= $(PWD)
