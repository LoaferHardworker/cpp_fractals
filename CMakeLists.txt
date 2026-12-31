cmake_minimum_required(VERSION 3.20)
project(cpp_fractals LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include(FetchContent)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.4
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.91.9b
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)

add_library(glad STATIC third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui_lib PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC glfw)

add_executable(cpp_fractals
  src/app/main.cpp
  src/app/InputController.cpp
  src/core/Animation.cpp
  src/render/GLContext.cpp
  src/render/Shader.cpp
  src/render/Renderer.cpp
  src/render/FractalRegistry.cpp
  src/render/GpuTimer.cpp
  src/render/RootTracker.cpp
  src/export/PngWriter.cpp
  src/export/VideoWriter.cpp
  src/ui/ImGuiLayer.cpp
  src/ui/Panels.cpp
  src/core/expr/Expr.cpp)

target_include_directories(cpp_fractals PRIVATE src third_party/stb)
target_compile_definitions(cpp_fractals PRIVATE
  GLFW_INCLUDE_NONE
  FRONTALAB_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders")
target_link_libraries(cpp_fractals PRIVATE glfw glad imgui_lib)

if(MSVC)
  target_compile_options(cpp_fractals PRIVATE /utf-8 /W4)
  set_property(TARGET cpp_fractals PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:cpp_fractals>")
  set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT cpp_fractals)
else()
  target_compile_options(cpp_fractals PRIVATE -Wall -Wextra)
endif()

add_custom_command(TARGET cpp_fractals POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:cpp_fractals>/shaders)