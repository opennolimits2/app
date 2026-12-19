include(FetchContent)
enable_language(C)

set(libtheora_directory "${CMAKE_BINARY_DIR}/third_party/libtheora")

FetchContent_Declare(libtheora_source
    URL https://downloads.xiph.org/releases/theora/libtheora-1.1.1.tar.gz
    URL_HASH SHA256=40952956c47811928d1e7922cda3bc1f427eb75680c3c37249c91e949054916b
    SOURCE_DIR "${libtheora_directory}"
    SOURCE_SUBDIR sources_only
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(libtheora_source)
set(libtheora_directory "${libtheora_source_SOURCE_DIR}")

set(libtheora_sources apiwrapper bitpack decapiwrapper decinfo decode dequant fragment huffdec idct info internal quant state)

set(libtheora_files "")
foreach(name IN LISTS libtheora_sources)
    list(APPEND libtheora_files "${libtheora_directory}/lib/${name}.c")
endforeach()

add_library(xiph_theora STATIC ${libtheora_files})
set_target_properties(xiph_theora PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(xiph_theora PRIVATE ${third_party_warnings_off})
target_include_directories(xiph_theora SYSTEM PUBLIC "${libtheora_directory}/include")
target_include_directories(xiph_theora PRIVATE "${libtheora_directory}/lib")
target_link_libraries(xiph_theora PUBLIC xiph_ogg)
