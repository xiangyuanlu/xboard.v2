set(TARGET_NAME modbus)
add_library(${TARGET_NAME} STATIC)


target_include_directories(${TARGET_NAME} PUBLIC "inc")

target_sources(${TARGET_NAME} PRIVATE
        "src/modbus.c"
        "src/modbus-data.c"
        "src/modbus-rtu.c"
        "src/modbus-tcp.c"
        )
