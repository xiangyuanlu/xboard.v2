
set(TARGET_NAME testvirtual)

add_executable(${TARGET_NAME} "test_virtual.cpp")

include(XLib)

target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_BOARD_INFO")
target_link_libraries(${TARGET_NAME} PRIVATE

dl
xlib::drvinf
pthread
)

