
set(TARGET_NAME drivers_util)
add_library(drivers_util)
add_library(drivers::util ALIAS drivers_util)


target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE  
"util.cpp"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"

)
