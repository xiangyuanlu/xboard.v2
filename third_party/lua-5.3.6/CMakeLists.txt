cmake_minimum_required(VERSION 3.3)
project(lua VERSION 5.3.6 LANGUAGES C CXX)

set(LIB_SOURCE src/lapi.c src/lauxlib.c src/lbaselib.c src/lbitlib.c
               src/lcode.c src/lcorolib.c src/lctype.c src/ldblib.c
               src/ldebug.c src/ldo.c src/ldump.c src/lfunc.c src/lgc.c
               src/linit.c src/liolib.c src/llex.c src/lmathlib.c src/lmem.c
               src/loadlib.c src/lobject.c src/lopcodes.c src/loslib.c
               src/lparser.c src/lstate.c src/lstring.c src/lstrlib.c
               src/ltable.c src/ltablib.c src/ltm.c src/lundump.c
               src/lutf8lib.c src/lvm.c src/lzio.c)

set(LIB_HEADERS src/lapi.h src/lauxlib.h src/lcode.h src/lctype.h src/ldebug.h
                src/ldo.h src/lfunc.h src/lgc.h src/llex.h src/llimits.h
                src/lmem.h src/lobject.h src/lopcodes.h src/lparser.h
                src/lprefix.h src/lstate.h src/lstring.h src/ltable.h src/ltm.h
                src/lua.h src/luaconf.h src/lualib.h src/lundump.h src/lvm.h
                src/lzio.h src/lua.hpp)
add_definitions(-DLUA_USE_POSIX)
add_library(lua-lib STATIC ${LIB_SOURCE} ${LIB_HEADERS})
target_compile_options(lua-lib PRIVATE -fPIC)
set_property(TARGET lua-lib PROPERTY OUTPUT_NAME lua)

target_include_directories(lua-lib PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/include>"
                                         "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
add_executable(lua-bin src/lua.c)
set_property(TARGET lua-bin PROPERTY OUTPUT_NAME lua)
target_link_libraries(lua-bin lua-lib m)

add_executable(luac src/luac.c)
target_link_libraries(luac lua-lib m)

enable_testing()
add_test(NAME version COMMAND lua-bin -v)

install(TARGETS lua-lib lua-bin luac
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib)
install(FILES src/lua.h src/luaconf.h src/lualib.h src/lauxlib.h src/lua.hpp
        DESTINATION include)
install(FILES doc/lua.1 doc/luac.1 DESTINATION man/man1)

set(CPACK_PACKAGE_VERSION "${lua_VERSION}")
set(CPACK_GENERATOR 7Z)
include(CPack)