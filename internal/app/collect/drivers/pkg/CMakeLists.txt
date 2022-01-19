set(TARGET_NAME driver_pkg)
add_library(${TARGET_NAME})

set(XBOARD_PKG_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../pkg")
set(DRIVERS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../drivers")

target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_BOARD_INFO")

target_include_directories(${TARGET_NAME} PUBLIC 
    "./"
    "${XBOARD_PKG_PATH}"
    "${DRIVERS_PATH}/pkg"
    )

target_sources(${TARGET_NAME} PRIVATE
    "board_builder.cpp"
    "board_manager.cpp"
    "agent_manager.cpp"
    "agent.cpp"
    "spot_build.cpp"
    "spot_parse.cpp"
    "scheduler_worker.cpp"
    "${DRIVERS_PATH}/pkg/check/check.cc"
    "${DRIVERS_PATH}/pkg/codec/codecmanger.cc"
    "${DRIVERS_PATH}/pkg/codec/codec.cc"
    "${XBOARD_PKG_PATH}/template/load_template.cpp"
)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

# find_package(Xlnt REQUIRED)
# target_link_libraries(${TARGET_NAME} PUBLIC util resource_toml OpenXLSX-static spdlog)
