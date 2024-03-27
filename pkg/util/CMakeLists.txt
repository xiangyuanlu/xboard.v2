set(TARGET_NAME utils)
add_library(${TARGET_NAME} STATIC)
add_library(xlib::utils ALIAS utils)
target_sources(${TARGET_NAME} PRIVATE

"archive/tar/microtar.c"
"crypto/Decrypt.cpp"
"crypto/sha.cpp"
"eeprom/eeprom.cc"
"eeprom/i2cbusses.cc"
"encrypt/Decrypt.cpp"
"encoding/hex/byte_to_hex.cc"
"log/log.cpp"
"os/dir.cpp"
"os/mount.cpp"
"strings/x_split.cc"
"strings/x_replace.cpp"
"sys_util/x_instruction.cpp"
"time/x_format.cpp"
"md5/md5.cpp"
"timer/timer.cc"
"file/file.cc"
"uuid/sole.hpp"
"system/system.cpp"
)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../"
)


target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_UTILS")


include(spdlog)
include(openssl)
target_link_libraries(${TARGET_NAME} PUBLIC
spdlog::spdlog
ssl
)