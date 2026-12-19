include(FetchContent)
enable_language(C)

set(LIBTYPE STATIC CACHE STRING "" FORCE)
set(ALSOFT_UTILS OFF CACHE BOOL "" FORCE)
set(ALSOFT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ALSOFT_TESTS OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL OFF CACHE BOOL "" FORCE)
set(ALSOFT_ENABLE_MODULES OFF CACHE BOOL "" FORCE)
set(ALSOFT_UPDATE_BUILD_VERSION OFF CACHE BOOL "" FORCE)

FetchContent_Declare(openal_source
    URL https://github.com/kcat/openal-soft/archive/2c78a52ef95da39423bdf06986f06bb1668f26c8.tar.gz
    URL_HASH SHA256=8738a6aa9ba280f670a7c12a50a483113ad14f1ca99bbf1d1fbca6728c39ad9b
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(openal_source)
target_compile_options(OpenAL PRIVATE ${third_party_warnings_off})
