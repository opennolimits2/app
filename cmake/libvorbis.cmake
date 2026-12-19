include(FetchContent)
enable_language(C)

set(libvorbis_directory "${CMAKE_BINARY_DIR}/third_party/libvorbis")

FetchContent_Declare(libvorbis_source
    URL https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.gz
    URL_HASH SHA256=0e982409a9c3fc82ee06e08205b1355e5c6aa4c36bca58146ef399621b0ce5ab
    SOURCE_DIR "${libvorbis_directory}"
    SOURCE_SUBDIR sources_only
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(libvorbis_source)
set(libvorbis_directory "${libvorbis_source_SOURCE_DIR}")

set(libvorbis_sources
    mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0 res0 mapping0 registry codebook sharedbook lookup bitrate
    vorbisfile
)

set(libvorbis_files "")
foreach(name IN LISTS libvorbis_sources)
    list(APPEND libvorbis_files "${libvorbis_directory}/lib/${name}.c")
endforeach()

add_library(xiph_vorbis STATIC ${libvorbis_files})
set_target_properties(xiph_vorbis PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(xiph_vorbis PRIVATE ${third_party_warnings_off})
target_include_directories(xiph_vorbis SYSTEM PUBLIC "${libvorbis_directory}/include")
target_include_directories(xiph_vorbis PRIVATE "${libvorbis_directory}/lib")
target_link_libraries(xiph_vorbis PUBLIC xiph_ogg)
