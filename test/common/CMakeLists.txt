set(CMAKE_CXX_FLAGS -pthread)
set(TARGET_NAME device_script)
add_executable(${TARGET_NAME} device_script.cpp)

include(nlohmann_json)
include(cinatra)
include(asio)

target_link_libraries(${TARGET_NAME} PRIVATE
cinatra
asio
nlohmann_json
)