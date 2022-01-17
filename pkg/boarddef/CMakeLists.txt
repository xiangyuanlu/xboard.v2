


set(TARGET_NAEM driverinf)
add_library(${TARGET_NAEM} INTERFACE)

target_compile_features(${TARGET_NAEM} INTERFACE cxx_std_17)

target_include_directories(${TARGET_NAEM} INTERFACE ${CMAKE_CURRENT_LIST_DIR})


