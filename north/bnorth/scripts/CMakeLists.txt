set(TARGET_NAME install_required)

add_executable(${TARGET_NAME} "install_required.cpp")

include(nlohmann_json)

target_link_libraries(${TARGET_NAME} PRIVATE
nlohmann_json
)