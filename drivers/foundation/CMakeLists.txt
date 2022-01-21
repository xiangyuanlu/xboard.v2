
set(TARGET_NAME foundation)
add_library(${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE

"src/board_builder.cpp"
"src/board_manager.cpp"
"src/agent_manager.cpp"
"src/abstract_agent.cpp"
"src/spot_build.cpp"
"src/spot_parse.cpp"
"src/scheduler_worker.cpp"
)

add_subdirectory(src/calc)
add_subdirectory(src/util)
add_subdirectory(src/check)
add_subdirectory(src/codec)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)


include(XLib)
target_include_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(${TARGET_NAME} PUBLIC 
codec
check
driverinf
xerror
xtemplate
pkg::transfer
pkg::utils
)