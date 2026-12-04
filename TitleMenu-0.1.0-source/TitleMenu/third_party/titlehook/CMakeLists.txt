add_library(minhook STATIC
  ../minhook/src/buffer.c ../minhook/src/hook.c ../minhook/src/trampoline.c
  ../minhook/src/hde/hde64.c)
target_include_directories(minhook PUBLIC ../minhook/include)
add_library(TitleHook SHARED
  src/core.cpp src/overlay.cpp src/console.cpp src/trace.cpp src/input.cpp src/spawn.cpp)
target_include_directories(TitleHook PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(TitleHook PRIVATE minhook psapi)
target_compile_options(TitleHook PRIVATE /W4 /EHa)
# Keep the host beside the plugin and attach tool for local smoke tests.
set_target_properties(TitleHook PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
