
set(TARGET_NAME check)
add_library(${TARGET_NAME})

add_library(drivers::check ALIAS check)
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE  
"check.cc"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"

)


target_link_libraries(${TARGET_NAME} PUBLIC  
drivers::util
)