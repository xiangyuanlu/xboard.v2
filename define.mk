CROSS					= 
CC      				= $(CROSS)g++
CXX     				= $(CROSS)g++
CFLAGS  				= -std=c++17 -g -Wall
CFLAGSSHARED			= $(CFLAGS) -fPIC

LD						= $(CROSS)g++
LDFLAGS 				= 

AR						= $(CROSS)ar
ARFLAGS 				= crsv

SHFLAGS					= -fPIC -shared

PROTOC					= protoc
PROTOCPATH				= third_party/grpc/cmake/build/third_party/protobuf
GRPC_CPP_PLUGIN 		= grpc_cpp_plugin
GRPC_CPP_PLUGIN_PATH	= third_party/grpc/cmake/build
