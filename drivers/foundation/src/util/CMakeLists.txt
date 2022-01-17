
set(TARGET_NAME util)
add_library(${TARGET_NAME})


target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE  
"util.cpp"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"

)
