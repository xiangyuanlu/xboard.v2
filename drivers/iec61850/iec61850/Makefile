LIBIEC_HOME=../..

PROJECT_BINARY_NAME = client_example1
PROJECT_SOURCES = Report.cpp Report.h main.cpp Model.cpp Model.h Dataset.cpp Dataset.h Connection.cpp Connection.h ReportPool.cpp ReportPool.h Board.cpp Board.h

include $(LIBIEC_HOME)/make/target_system.mk
include $(LIBIEC_HOME)/make/stack_includes.mk

all:	$(PROJECT_BINARY_NAME)

include $(LIBIEC_HOME)/make/common_targets.mk

$(PROJECT_BINARY_NAME):	$(PROJECT_SOURCES) $(LIB_NAME)
	g++ -std=c++11 $(CFLAGS) $(LDFLAGS) -o $(PROJECT_BINARY_NAME) $(PROJECT_SOURCES) $(INCLUDES) $(LIB_NAME) $(LDLIBS)

clean:
	rm -f $(PROJECT_BINARY_NAME)
