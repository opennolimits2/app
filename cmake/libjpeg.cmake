include(FetchContent)
enable_language(C)

set(libjpeg_directory "${CMAKE_BINARY_DIR}/third_party/libjpeg")

FetchContent_Declare(libjpeg_source
    URL https://www.ijg.org/files/jpegsrc.v9e.tar.gz
    URL_HASH SHA256=4077d6a6a75aeb01884f708919d25934c93305e49f7e3f36db9129320e6f4f3d
    SOURCE_DIR "${libjpeg_directory}"
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(libjpeg_source)
set(libjpeg_directory "${libjpeg_source_SOURCE_DIR}")

set(libjpeg_sources
    jaricom jcapimin jcapistd jcarith jccoefct jccolor jcdctmgr jchuff jcinit jcmainct jcmarker jcmaster jcomapi jcparam jcprepct jcsample
    jctrans jdapimin jdapistd jdarith jdatadst jdatasrc jdcoefct jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker jdmaster jdmerge jdpostct
    jdsample jdtrans jerror jfdctflt jfdctfst jfdctint jidctflt jidctfst jidctint jquant1 jquant2 jutils jmemmgr jmemnobs
)

set(libjpeg_files "")
foreach(name IN LISTS libjpeg_sources)
    list(APPEND libjpeg_files "${libjpeg_directory}/${name}.c")
endforeach()

add_library(ijg_jpeg STATIC ${libjpeg_files})
set_target_properties(ijg_jpeg PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(ijg_jpeg PRIVATE ${third_party_warnings_off})
target_include_directories(ijg_jpeg SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/cmake/libjpeg" "${libjpeg_directory}")
