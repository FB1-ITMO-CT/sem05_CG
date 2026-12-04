cmake_minimum_required(VERSION 3.16)

project(gltfloader LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS Core Widgets OpenGL OpenGLWidgets)
    set(QT_OPENGL_TARGET Qt6::OpenGLWidgets)
else()
    find_package(Qt5 REQUIRED COMPONENTS Core Widgets OpenGL)
    set(QT_OPENGL_TARGET Qt5::OpenGL)
endif()

add_library(gltfloader SHARED
  gltfloader_global.h
  gltfloader.h
  gltfloader.cpp
  gltfmodel.h
  gltfmodel.cpp
)

target_include_directories(gltfloader PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/tinygltf
)

add_subdirectory(tinygltf)
target_link_libraries(gltfloader PRIVATE 
  Qt::Widgets ${QT_OPENGL_TARGET}
  tinygltf
)

target_compile_definitions(gltfloader PRIVATE GLTFLOADER_LIBRARY)
