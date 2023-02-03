

set(TARGET_NAME testlocalos)

add_executable(${TARGET_NAME} "test_localos.cpp")

include(XLib)

target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_BOARD_INFO")
target_link_libraries(${TARGET_NAME} PRIVATE

dl
xlib::drvinf
pthread
)


