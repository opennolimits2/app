include(FetchContent)
enable_language(C)

set(libflac_directory "${CMAKE_BINARY_DIR}/third_party/libflac")

FetchContent_Declare(libflac_source
    URL https://downloads.xiph.org/releases/flac/flac-1.4.3.tar.xz
    URL_HASH SHA256=6c58e69cd22348f441b861092b825e591d0b822e106de6eb0ee4d05d27205b70
    SOURCE_DIR "${libflac_directory}"
    SOURCE_SUBDIR sources_only
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(libflac_source)
set(libflac_directory "${libflac_source_SOURCE_DIR}")

set(libflac_sources bitmath bitreader cpu crc fixed float format lpc md5 memory metadata_iterators metadata_object stream_decoder)

set(libflac_files "")
foreach(name IN LISTS libflac_sources)
    list(APPEND libflac_files "${libflac_directory}/src/libFLAC/${name}.c")
endforeach()

add_library(xiph_flac STATIC ${libflac_files})
set_target_properties(xiph_flac PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(xiph_flac PRIVATE ${third_party_warnings_off})
target_compile_definitions(xiph_flac PRIVATE PACKAGE_VERSION="1.4.3" FLAC__NO_ASM FLAC__HAS_OGG=0 ENABLE_64_BIT_WORDS=1 HAVE_STDINT_H=1 HAVE_LROUND=1 _GNU_SOURCE
    PUBLIC FLAC__NO_DLL)
target_include_directories(xiph_flac SYSTEM PUBLIC "${libflac_directory}/include")
target_include_directories(xiph_flac PRIVATE "${libflac_directory}/src/libFLAC/include")
if(WIN32)
    target_sources(xiph_flac PRIVATE "${libflac_directory}/src/share/win_utf8_io/win_utf8_io.c")
    target_compile_definitions(xiph_flac PRIVATE HAVE_FSEEKO)
elseif(NOT APPLE)
    target_link_libraries(xiph_flac PUBLIC m)
endif()
