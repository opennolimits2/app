include(FetchContent)

FetchContent_Declare(tinygltf_source
    URL https://github.com/syoyo/tinygltf/archive/516e246ce3746e692f6ab222fbb8eac4dbbc9dcc.tar.gz
    URL_HASH SHA256=10816f609d2ed1735447d78a09d53a8eccd6ae2a99f0b79176d02062e5797974
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_MakeAvailable(tinygltf_source)

add_library(tinygltf STATIC src/third_party/tinygltf/tinygltf.cpp)
target_compile_options(tinygltf PRIVATE ${third_party_warnings_off})
target_include_directories(tinygltf PRIVATE src)
target_include_directories(tinygltf SYSTEM PUBLIC "${tinygltf_source_SOURCE_DIR}")
