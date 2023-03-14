
set(TARGET_NAME commom)
add_library(${TARGET_NAME})
target_sources(${TARGET_NAME} PRIVATE
"blob_file_mgr.cpp"
"debug_logger.cpp"
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(cinatra)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party" 
)
target_link_libraries(${TARGET_NAME} PUBLIC 
cinatra
asio
platform_pkg
xlib::utils
)