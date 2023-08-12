add_subdirectory(common)
# add_subdirectory(tests)
# 编译哪个运营商的北向B接口，就添加哪个目录
# 电信集团B接口
add_subdirectory(CTCC)
add_subdirectory(HNEP)

add_subdirectory(ftp)
add_subdirectory(scripts)
