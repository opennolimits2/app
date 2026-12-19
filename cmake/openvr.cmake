include(FetchContent)

FetchContent_Declare(openvr_source
    URL https://github.com/ValveSoftware/openvr/archive/refs/tags/v1.16.8.tar.gz
    URL_HASH SHA256=387c98c0540f66595c4594e5f3340a1095dd90e954ff14fd5d89cc849ba32d1b
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_MakeAvailable(openvr_source)

set(openvr_source_names
    openvr_api_public jsoncpp vrcommon/dirtools_public vrcommon/envvartools_public vrcommon/pathtools_public
    vrcommon/sharedlibtools_public vrcommon/hmderrors_public vrcommon/vrpathregistry_public vrcommon/strtools_public
)
list(TRANSFORM openvr_source_names PREPEND "${openvr_source_SOURCE_DIR}/src/")
list(TRANSFORM openvr_source_names APPEND ".cpp")

file(GLOB openvr_common_headers "${openvr_source_SOURCE_DIR}/src/vrcommon/*.h")
list(REMOVE_ITEM openvr_common_headers "${openvr_source_SOURCE_DIR}/src/vrcommon/strtools_public.h")
file(COPY ${openvr_common_headers} DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/openvr_include/vrcore")
file(READ "${openvr_source_SOURCE_DIR}/src/vrcommon/strtools_public.h" openvr_string_tools)
string(REPLACE "defined( _WIN32 ) && _MSC_VER < 1800" "defined( _MSC_VER ) && _MSC_VER < 1800" openvr_string_tools "${openvr_string_tools}")
string(REPLACE "#include <stdint.h>" "#include <stdarg.h>\n#include <stdint.h>" openvr_string_tools "${openvr_string_tools}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/openvr_include/vrcore/strtools_public.h" CONTENT "${openvr_string_tools}" @ONLY)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/openvr_include/vrcore/assert.h"
    "#pragma once\n#include <assert.h>\n#define AssertMsg(condition, message) assert((condition) && (message))\n")

add_library(openvr_api STATIC ${openvr_source_names})
set_target_properties(openvr_api PROPERTIES CXX_STANDARD 11 CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden)
target_include_directories(openvr_api PRIVATE "${openvr_source_SOURCE_DIR}/src" "${openvr_source_SOURCE_DIR}/src/vrcommon"
    "${CMAKE_CURRENT_BINARY_DIR}/openvr_include")
target_include_directories(openvr_api SYSTEM PUBLIC "${openvr_source_SOURCE_DIR}/headers")
target_compile_definitions(openvr_api PRIVATE VR_API_PUBLIC PUBLIC OPENVR_BUILD_STATIC)
target_compile_options(openvr_api PRIVATE ${third_party_warnings_off})
if(APPLE)
    target_compile_definitions(openvr_api PRIVATE OSX POSIX)
    set_source_files_properties("${openvr_source_SOURCE_DIR}/src/vrcommon/pathtools_public.cpp" "${openvr_source_SOURCE_DIR}/src/vrcommon/vrpathregistry_public.cpp"
        PROPERTIES COMPILE_OPTIONS "-xobjective-c++")
    target_link_libraries(openvr_api PUBLIC "-framework Foundation")
elseif(WIN32)
    target_compile_definitions(openvr_api PRIVATE WIN32 $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},8>:WIN64>)
else()
    target_compile_definitions(openvr_api PRIVATE LINUX POSIX LINUX64)
    target_link_libraries(openvr_api PUBLIC ${CMAKE_DL_LIBS})
endif()

