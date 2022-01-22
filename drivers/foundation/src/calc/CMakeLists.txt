

set(TARGET_NAME calc)
add_library(${TARGET_NAME})
add_library(drivers::calc ALIAS calc)

include(tinyexpr)
include(lua5)
include(sol2)
target_sources(${TARGET_NAME} PRIVATE  
"calc_engine.cpp"
"expr/expr_engine.cpp"
"lua/lua_engine.cpp"
)

target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)
target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
PRIVATE
"${CMAKE_CURRENT_LIST_DIR}/expr"
"${CMAKE_CURRENT_LIST_DIR}/lua"
)

target_link_libraries(${TARGET_NAME} PRIVATE
tinyexpr
lua-lib 
sol2::sol2
)