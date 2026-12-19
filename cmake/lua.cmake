include(FetchContent)
enable_language(C)

FetchContent_Declare(lua_source
    URL https://www.lua.org/ftp/lua-5.4.7.tar.gz
    URL_HASH SHA256=9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_Declare(sol2_source
    URL https://github.com/ThePhD/sol2/archive/refs/tags/v3.5.0.tar.gz
    URL_HASH SHA256=86c0f6d2836b184a250fc2907091c076bf53c9603dd291eaebade36cc342e13c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_MakeAvailable(lua_source sol2_source)

set(lua_source_names
    lapi lauxlib lbaselib lcode lcorolib lctype ldblib ldebug ldo ldump lfunc lgc linit liolib llex
    lmathlib lmem loadlib lobject lopcodes loslib lparser lstate lstring lstrlib ltable ltablib ltm
    lundump lutf8lib lvm lzio
)
list(TRANSFORM lua_source_names PREPEND "${lua_source_SOURCE_DIR}/src/")
list(TRANSFORM lua_source_names APPEND ".c")

add_library(lua_runtime STATIC ${lua_source_names})
target_include_directories(lua_runtime SYSTEM PUBLIC "${lua_source_SOURCE_DIR}/src" "${sol2_source_SOURCE_DIR}/include")
if(APPLE)
    target_compile_definitions(lua_runtime PRIVATE LUA_USE_MACOSX)
elseif(NOT WIN32)
    target_compile_definitions(lua_runtime PRIVATE LUA_USE_LINUX)
endif()
target_compile_options(lua_runtime PRIVATE ${third_party_warnings_off})
