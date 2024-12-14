
set(TARGET_NAME util)
add_library(${TARGET_NAME})
add_library(drivers::util ALIAS util)

target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)
include(abseil)
target_sources(${TARGET_NAME} PRIVATE  
"util.cpp"
"io_utils.cpp"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"

)
target_link_libraries(${TARGET_NAME} PUBLIC  
absl::strings
)