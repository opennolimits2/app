include(FetchContent)
enable_language(C)

set(libogg_directory "${CMAKE_BINARY_DIR}/third_party/libogg")

FetchContent_Declare(libogg_source
    URL https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.gz
    URL_HASH SHA256=0eb4b4b9420a0f51db142ba3f9c64b333f826532dc0f48c6410ae51f4799b664
    SOURCE_DIR "${libogg_directory}"
    SOURCE_SUBDIR sources_only
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(libogg_source)
set(libogg_directory "${libogg_source_SOURCE_DIR}")

add_library(xiph_ogg STATIC "${libogg_directory}/src/bitwise.c" "${libogg_directory}/src/framing.c")
set_target_properties(xiph_ogg PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(xiph_ogg PRIVATE ${third_party_warnings_off})
target_include_directories(xiph_ogg SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/cmake/libogg" "${libogg_directory}/include")
