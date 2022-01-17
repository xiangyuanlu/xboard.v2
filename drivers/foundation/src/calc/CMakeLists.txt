

set(TARGET_NAME calc)
add_library(${TARGET_NAME})


include(tinyexpr)

target_sources(${TARGET_NAME} PRIVATE  
"expr/expr_engine.cpp"
"lua/lua_engine.cpp"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/expr"
"${CMAKE_CURRENT_LIST_DIR}/lua"
)

target_link_libraries(${TARGET_NAME} PRIVATE
tinyexpr
)