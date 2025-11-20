
set(TARGET_NAME codec)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../../cmake;${CMAKE_MODULE_PATH}")
include(abseil)
include(nlohmann_json)
include(XLib)
add_library(${TARGET_NAME})
add_library(drivers::codec ALIAS codec)
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE  
"codec_manager.cc"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
)

target_link_libraries(${TARGET_NAME} PUBLIC  
nlohmann_json
xlib::utils
drivers::util
absl::strings

)

