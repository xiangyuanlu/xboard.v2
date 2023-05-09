
set(TARGET_NAME common)
add_library(${TARGET_NAME})
target_sources(${TARGET_NAME} PRIVATE
"blob_file_mgr.cpp"
"debug_logger.cpp"
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(cinatra)


target_link_libraries(${TARGET_NAME} PUBLIC 
cinatra
asio
platform_pkg
xlib::utils
)