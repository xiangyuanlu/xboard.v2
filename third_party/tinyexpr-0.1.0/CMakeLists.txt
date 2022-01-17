

set(TARGET_NAME "tinyexpr")



add_library(${TARGET_NAME})

target_include_directories(${TARGET_NAME} PUBLIC "./")
target_sources(${TARGET_NAME} PRIVATE 
"tinyexpr.c"
)


target_compile_options(${TARGET_NAME} PRIVATE "-fPIC")



