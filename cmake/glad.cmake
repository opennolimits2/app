enable_language(C)

add_library(glad STATIC src/third_party/glad/src/gl.c)
target_compile_options(glad PRIVATE ${third_party_warnings_off})
target_include_directories(glad SYSTEM PUBLIC src/third_party/glad/include)
