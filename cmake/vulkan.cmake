include(FetchContent)

FetchContent_Declare(vulkan_headers_source
    URL https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/vulkan-sdk-1.4.363.0.tar.gz
    URL_HASH SHA256=4a078be12bef21cfebc09d878b77a63cff9d68f899254a0b00d0e37ef73e7f7e
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_Declare(volk_source
    URL https://github.com/zeux/volk/archive/refs/tags/vulkan-sdk-1.4.363.0.tar.gz
    URL_HASH SHA256=1547d8d74395d4048fb3f4a6313da56db626e89b55db238d0d7e8944c8a645f3
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_Declare(vulkan_memory_allocator_source
    URL https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/archive/refs/tags/v3.5.0.tar.gz
    URL_HASH SHA256=c5f3db848fca9cb9726b41f256cc3007773321fa92a86d1e0902e66474e8a9e3
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR not_a_cmake_project
)
FetchContent_Declare(glslang_source
    URL https://github.com/KhronosGroup/glslang/archive/refs/tags/16.7.0.tar.gz
    URL_HASH SHA256=68b6beb0d4575fdac61b0530a46a427993543124f751fd08954048b4bf6ec04e
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(vulkan_headers_source volk_source vulkan_memory_allocator_source)

add_library(vulkan_headers INTERFACE)
target_include_directories(vulkan_headers SYSTEM INTERFACE "${vulkan_headers_source_SOURCE_DIR}/include")

set_source_files_properties("${volk_source_SOURCE_DIR}/volk.c" PROPERTIES LANGUAGE CXX)
add_library(volk STATIC "${volk_source_SOURCE_DIR}/volk.c")
target_compile_definitions(volk PUBLIC VOLK_NAMESPACE)
target_compile_options(volk PRIVATE ${third_party_warnings_off})
target_include_directories(volk SYSTEM PUBLIC "${volk_source_SOURCE_DIR}")
target_link_libraries(volk PUBLIC vulkan_headers ${CMAKE_DL_LIBS})

add_library(vulkan_memory_allocator STATIC src/third_party/vulkan_memory_allocator/vk_mem_alloc.cpp)
target_compile_options(vulkan_memory_allocator PRIVATE ${third_party_warnings_off})
target_include_directories(vulkan_memory_allocator SYSTEM PUBLIC "${vulkan_memory_allocator_source_SOURCE_DIR}/include")
target_compile_definitions(vulkan_memory_allocator PUBLIC VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=0)
target_link_libraries(vulkan_memory_allocator PUBLIC volk)

set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_JS OFF CACHE BOOL "" FORCE)
set(ENABLE_PCH OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glslang_source)
foreach(glslang_target IN ITEMS glslang glslang-default-resource-limits GenericCodeGen MachineIndependent OSDependent)
    if(TARGET ${glslang_target})
        target_compile_options(${glslang_target} PRIVATE ${third_party_warnings_off})
    endif()
endforeach()

add_library(vulkan_dependencies INTERFACE)
target_link_libraries(vulkan_dependencies INTERFACE volk vulkan_memory_allocator glslang::glslang glslang::glslang-default-resource-limits)

if(APPLE)
    FetchContent_Declare(moltenvk_source
        URL https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar
        URL_HASH SHA256=f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR not_a_cmake_project
    )
    FetchContent_MakeAvailable(moltenvk_source)
    add_library(moltenvk STATIC IMPORTED)
    set_target_properties(moltenvk PROPERTIES
        IMPORTED_LOCATION "${moltenvk_source_SOURCE_DIR}/MoltenVK/static/MoltenVK.xcframework/macos-arm64_x86_64/libMoltenVK.a")
    target_link_libraries(moltenvk INTERFACE "-framework Metal" "-framework QuartzCore" "-framework IOSurface" "-framework IOKit"
        "-framework Foundation" "-framework CoreGraphics" "-framework AppKit")
    target_link_libraries(vulkan_dependencies INTERFACE moltenvk)
endif()
