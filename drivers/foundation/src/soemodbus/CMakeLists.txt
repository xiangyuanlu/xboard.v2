

set(TARGET_NAME soemodbus)
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../../cmake;${CMAKE_MODULE_PATH}")
add_library(${TARGET_NAME})
add_library(drivers::soemodbus ALIAS soemodbus)

include(XLib)
include(lua5)
include(sol2)

target_sources(${TARGET_NAME} PRIVATE
"soe_command.cpp"
"soe_flow.cpp"
"soe_app.cpp"
)

target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)
target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
)

target_link_libraries(${TARGET_NAME} PRIVATE
lua-lib
xlib::transfer
drivers::check
drivers::interp
sol2::sol2
foundation
)




