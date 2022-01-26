# 编译目标结果
all : subdir $(BIN) $(STATICLIB) $(DYNAMICLIB)

# 遍历子目录执行make
subdir:
	$(foreach DIR, $(PRICOMPILEDIRS) $(OTHERDIRS), make -C $(DIR);)

# 编译二进制
ifneq ($(BIN),)
$(BIN) : $(BIN_OBJS)
	$(LD) -o $@ $^ $(BIN_LIBS)
endif

# 编译静态库
ifneq ($(STATICLIB),)
$(STATICLIB) : $(STATICLIB_OBJS)
	$(AR) $(ARFLAGS) $@ $^
endif

# 编译动态库
ifneq ($(DYNAMICLIB),)
CFLAGS += -fPIC
$(DYNAMICLIB) : $(DYNAMICLIB_OBJS)
	$(CC) $(SHFLAGS) -o $@ $^ $(DYNAMICLIB_LIBS)
endif

# .o文件由相应.c .cc .cpp文件生成
%.o: %.c
	$(CC) -c $^ $(INC) $(CFLAGS)
%.o: %.cc
	$(CC) -c $^ $(INC) $(CFLAGS)
%.o: %.cpp
	$(CC) -c $^ $(INC) $(CFLAGS)

# 生成pb源文件
.PRECIOUS: %.grpc.pb.cc
%.grpc.pb.cc: %.proto
	$(MAINPATH)/$(PROTOCPATH)/$(PROTOC) -I$(MAINPATH) -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src --grpc_out=$(MAINPATH) --plugin=protoc-gen-grpc=$(MAINPATH)/$(GRPC_CPP_PLUGIN_PATH)/$(GRPC_CPP_PLUGIN) $(CURPATH)/$<
	sed -i 's#class Service : public #class Service : virtual public #' $(patsubst %.cc,%.h,$@)
.PRECIOUS: %.pb.cc
%.pb.cc: %.proto
	$(MAINPATH)/$(PROTOCPATH)/$(PROTOC) -I$(MAINPATH) -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src --cpp_out=$(MAINPATH) $(CURPATH)/$<

# 删除目标和可执行文件
clean : cleansubdir
	rm -f $(OBJS) $(BIN) $(STATICLIB) $(DYNAMICLIB) *.pb.cc *.pb.h

# 遍历子目录执行make clean
cleansubdir :
	$(foreach DIR, $(PRICOMPILEDIRS) $(OTHERDIRS), make -C $(DIR) clean;)

# 伪目标
.PHONY: all clean

