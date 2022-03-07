


set(TARGET_NAEM driverinf)
add_library(${TARGET_NAEM} INTERFACE)
add_library(xlib::drvinf ALIAS driverinf)
target_compile_features(${TARGET_NAEM} INTERFACE cxx_std_17)
target_compile_definitions(${TARGET_NAEM} INTERFACE "CAKE_INCLUDE_BOARD_INFO")
target_include_directories(${TARGET_NAEM} INTERFACE ${CMAKE_CURRENT_LIST_DIR})


