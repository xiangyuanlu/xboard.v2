add_library(asio INTERFACE)
target_compile_features(asio INTERFACE cxx_std_17)

target_include_directories(asio INTERFACE "include")