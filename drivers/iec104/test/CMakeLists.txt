

set(TARGET_NAME testiec104)

add_executable(${TARGET_NAME} "test_iec104.cpp")

include(XLib)

target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_BOARD_INFO")
target_link_libraries(${TARGET_NAME} PRIVATE

dl
xlib::drvinf
pthread
)


