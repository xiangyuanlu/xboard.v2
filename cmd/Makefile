# 排除目录
EXCLUDEDIRS := .git

# 深度为1的子目录
SUBDIRS := $(shell find . -type d -maxdepth 1)

# 去掉目录名前面的./
SUBDIRS := $(basename $(patsubst ./%, %, $(SUBDIRS)))

# 过滤指定目录
SUBDIRS := $(filter-out $(EXCLUDEDIRS), $(SUBDIRS))

# 伪目标
.PHONY: all clean

# 遍历子目录执行make
all:
	$(foreach DIR, $(SUBDIRS), make -C $(DIR) all;)

# 遍历子目录执行make clean
clean:
	$(foreach DIR, $(SUBDIRS), make -C $(DIR) clean;)

