include(FetchContent)

FetchContent_Declare(
    mosquitto 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/mosquitto-2.0.14
)

FetchContent_MakeAvailable(mosquitto)