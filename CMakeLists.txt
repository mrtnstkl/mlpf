cmake_minimum_required(VERSION 3.20)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile commands")

project(mlpf VERSION 1.0.0 LANGUAGES C CXX)

# If MLPF_OMP=ON, various pipeline steps will be parallelized by OpenMP.
# This especially benefits the performance of the distance culler.
option(MLPF_OMP "Enable OpenMP support" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Build the GLFW example programs" FORCE)
set(GLFW_BUILD_DOCS OFF)
set(GLFW_INSTALL OFF)
set(GLM_BUILD_LIBRARY OFF)
add_subdirectory(vendor/glfw)
add_subdirectory(vendor/glm)
add_subdirectory(vendor/json)

set(DODO_BUILD_EXAMPLES OFF CACHE BOOL "Build dodo example programs" FORCE)
add_subdirectory(vendor/dodo)

# Use the same GLM headers in dodo and the app. Dodo uses GTX extensions.
target_include_directories(dodo BEFORE PRIVATE vendor/glm)
target_compile_definitions(dodo PUBLIC GLM_ENABLE_EXPERIMENTAL)

add_library(imgui STATIC
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_demo.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/backends/imgui_impl_glfw.cpp
    vendor/imgui/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC vendor/imgui vendor/imgui/backends)
target_link_libraries(imgui PRIVATE glfw OpenGL::GL ${CMAKE_DL_LIBS})

add_library(implot STATIC
    vendor/implot/implot.cpp
    vendor/implot/implot_demo.cpp
    vendor/implot/implot_items.cpp
)
target_include_directories(implot PUBLIC vendor/implot)
target_link_libraries(implot PUBLIC imgui)

add_library(stb INTERFACE)
target_include_directories(stb INTERFACE vendor/stb)

add_library(filewatch INTERFACE)
target_include_directories(filewatch INTERFACE vendor/filewatch)
target_link_libraries(filewatch INTERFACE Threads::Threads)
if(APPLE)
    find_library(CORE_SERVICES_FRAMEWORK CoreServices REQUIRED)
    find_library(CORE_FOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    target_link_libraries(filewatch INTERFACE
        "${CORE_SERVICES_FRAMEWORK}"
        "${CORE_FOUNDATION_FRAMEWORK}"
    )
endif()

file(GLOB_RECURSE app_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cxx"
)
add_executable(mlpf ${app_sources})
target_compile_definitions(mlpf PRIVATE
    MLPF_VERSION="${PROJECT_VERSION}"
    MLPF_OMP=${MLPF_OMP}
)
target_include_directories(mlpf PRIVATE
    src
    src/app
    src/labels
    src/map
    src/point-layers
    src/util
    src/windows
    vendor/json/include/nlohmann
)
target_link_libraries(mlpf PRIVATE
    OpenGL::GL
    glfw
    glm::glm
    imgui
    implot
    stb
    nlohmann_json::nlohmann_json
    filewatch
    dodo::dodo
)
if (MLPF_OMP)
		find_package(OpenMP REQUIRED)
		target_link_libraries(mlpf PRIVATE OpenMP::OpenMP_CXX)
endif()
