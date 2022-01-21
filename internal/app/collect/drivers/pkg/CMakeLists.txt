set(TARGET_NAME driver_pkg)
add_library(${TARGET_NAME})

set(XBOARD_PKG_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../pkg")
set(DRIVERS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../drivers")
# set(THIRD_PARTY_HATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../third_party")

target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_BOARD_INFO")

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake;${CMAKE_MODULE_PATH}")
include(openxlsx)
include(spdlog)

target_include_directories(${TARGET_NAME} PUBLIC 
    "./"
    "${XBOARD_PKG_PATH}"
    "${XBOARD_PKG_PATH}/util/log"
    "${DRIVERS_PATH}/pkg"
    )

target_sources(${TARGET_NAME} PRIVATE
    "board_builder.cpp"
    "board_manager.cpp"
    "agent_manager.cpp"
    "abstract_agent.cpp"
    "spot_build.cpp"
    "spot_parse.cpp"
    "scheduler_worker.cpp"
    "string_util.cpp"
    "${DRIVERS_PATH}/pkg/check/check.cc"
    "${DRIVERS_PATH}/pkg/codec/codecmanger.cc"
    "${DRIVERS_PATH}/pkg/codec/codec.cc"
    "${XBOARD_PKG_PATH}/template/load_template.cpp"
    "${XBOARD_PKG_PATH}/util/log/log.cpp"
)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_link_libraries(${TARGET_NAME} PUBLIC OpenXLSX-static spdlog pthread)
