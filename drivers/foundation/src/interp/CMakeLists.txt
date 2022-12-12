

set(TARGET_NAME interp)
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../../cmake;${CMAKE_MODULE_PATH}")
add_library(${TARGET_NAME})
add_library(drivers::interp ALIAS interp)
include(abseil)
include(XLib)
include(lua5)
include(sol2)
target_sources(${TARGET_NAME} PRIVATE
"runtime_lua.cpp"
)

target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)
target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
)

target_link_libraries(${TARGET_NAME} PRIVATE
lua-lib
xlib::utils
xlib::transfer
drivers::check
drivers::config
sol2::sol2
absl::strings
)




