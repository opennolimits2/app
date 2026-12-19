include(FetchContent)

FetchContent_Declare(nanosvg_source
    URL https://github.com/memononen/nanosvg/archive/239e102ec2c691f2902e20ace2ed36ee4a35cfe6.tar.gz
    URL_HASH SHA256=2bc68bdb518d7800252042e5cad50a0ab321596f0cbf49ef2a752926329063d2
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_MakeAvailable(nanosvg_source)

add_library(nanosvg STATIC src/third_party/nanosvg/nanosvg.cpp)
target_compile_options(nanosvg PRIVATE ${third_party_warnings_off})
target_include_directories(nanosvg SYSTEM PUBLIC "${nanosvg_source_SOURCE_DIR}/src")
