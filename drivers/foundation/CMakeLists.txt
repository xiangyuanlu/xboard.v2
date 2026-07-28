
set(TARGET_NAME foundation)

add_compile_options(-fPIC)

add_library(${TARGET_NAME} )

add_library(drivers::foundation ALIAS foundation)

target_sources(${TARGET_NAME} PRIVATE
"src/board.cpp"
"src/board_state.cpp"
"src/command.cpp"
"src/board_manager.cpp"
"src/agent_manager.cpp"

"src/abstract_agent.cpp"
"src/spot_build.cpp"
"src/spot_parse.cpp"
"src/scheduler_worker.cpp"
"src/collect_thread_watchdog.cpp"
"src/command_executor.cpp"
"src/command_log.cpp"
"src/spot_value_manager.cpp"
"src/package_capture.cpp"
"src/template_manager.cpp"
"src/soemodbus/soe_command.cpp"
"src/soemodbus/soe_flow.cpp"
"src/soemodbus/soe_app.cpp"
)

add_subdirectory(src/calc)
add_subdirectory(src/util)
add_subdirectory(src/check)
add_subdirectory(src/codec)
add_subdirectory(src/interp)
add_subdirectory(src/config)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(abseil)
include(nlohmann_json)
include(lua5)
include(sol2)
# include(prometheus)
target_include_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/src")
target_include_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}../../")
target_link_libraries(${TARGET_NAME} PUBLIC 
ha_pkg
drivers::check
drivers::codec
drivers::calc
drivers::interp
drivers::config
xlib::drvinf
xlib::error
xlib::template
xlib::transfer
xlib::utils
absl::strings
absl::str_format
nlohmann_json
lua-lib
sol2::sol2

)
