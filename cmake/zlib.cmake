include(FetchContent)
enable_language(C)

FetchContent_Declare(zlib_source
    URL https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz
    URL_HASH SHA256=bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_MakeAvailable(zlib_source)

set(zlib_source_names adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate inftrees trees uncompr zutil)
list(TRANSFORM zlib_source_names PREPEND "${zlib_source_SOURCE_DIR}/")
list(TRANSFORM zlib_source_names APPEND ".c")

add_library(zlib STATIC ${zlib_source_names})
target_compile_options(zlib PRIVATE ${third_party_warnings_off})
target_include_directories(zlib SYSTEM PUBLIC "${zlib_source_SOURCE_DIR}")
if(NOT WIN32)
    target_compile_definitions(zlib PRIVATE HAVE_UNISTD_H=1)
endif()
