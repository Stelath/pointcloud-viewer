cmake_minimum_required(VERSION 3.20)

project(pointcloud_viewer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.3.8
)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG v0.1.36
)
FetchContent_MakeAvailable(glad)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG docking
)
FetchContent_GetProperties(imgui)
if (NOT imgui_POPULATED)
    FetchContent_Populate(imgui)
    add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(imgui PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
        ${imgui_SOURCE_DIR}/misc/cpp
    )
    target_link_libraries(imgui PUBLIC glfw glad)
    target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLAD GLFW_INCLUDE_NONE)
endif()

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 0.9.9.8
)
FetchContent_MakeAvailable(glm)

FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG master
)
FetchContent_MakeAvailable(stb)

find_package(OpenGL REQUIRED)

set(SOURCES
    src/app/main.cpp
    src/ui/MainWindow.cpp
    src/view/PointCloudViewerWidget.cpp
    src/view/ImageViewerWidget.cpp
    src/core/PointCloudLoader.cpp
    src/core/TimelineController.cpp
)

set(HEADERS
    include/pointcloud_viewer/ui/MainWindow.h
    include/pointcloud_viewer/view/PointCloudViewerWidget.h
    include/pointcloud_viewer/view/ImageViewerWidget.h
    include/pointcloud_viewer/core/PointCloudLoader.h
    include/pointcloud_viewer/core/TimelineController.h
    include/pointcloud_viewer/core/PointCloudData.h
)

add_executable(pointcloud_viewer
    ${SOURCES}
    ${HEADERS}
)

target_include_directories(pointcloud_viewer PRIVATE
    include
    ${glad_SOURCE_DIR}/include
    ${glad_BINARY_DIR}/include
    ${stb_SOURCE_DIR}
)

target_link_libraries(pointcloud_viewer PRIVATE
    imgui
    glfw
    glad
    glm::glm
    OpenGL::GL
)

target_compile_definitions(pointcloud_viewer PRIVATE
    IMGUI_IMPL_OPENGL_LOADER_GLAD
    GLFW_INCLUDE_NONE
)

if (APPLE)
    set_target_properties(pointcloud_viewer PROPERTIES MACOSX_BUNDLE TRUE)
elseif (WIN32)
    set_target_properties(pointcloud_viewer PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
