set(TARGET_NAME cmdbapi)
add_library(${TARGET_NAME} STATIC)
add_library(xlib::cmdbapi ALIAS cmdbapi)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)

include(asio)
include(cinatra)

target_sources(${TARGET_NAME} PRIVATE 
"cm_http_ke.cc"
"cm_http.cc"
"cmjson.cc"
"resource_helper.cc"
"resource.cpp"
)

target_include_directories(${TARGET_NAME} PUBLIC 

"${CMAKE_CURRENT_LIST_DIR}"
)

target_compile_definitions(${TARGET_NAME} PUBLIC "CMAKE_INCLUDE_CMDB")

target_link_libraries(${TARGET_NAME} PUBLIC 
xlib::utils
asio
cinatra
)