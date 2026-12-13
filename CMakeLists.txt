cmake_minimum_required(VERSION 4.3)
project(VariableRateShading)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(ext/glfw)

set(GLAD_SRC ext/glad/glad.c
        shader.h
        stb_image.h
        camera.h)

add_executable(VariableRateShading main.cpp ${GLAD_SRC})

target_include_directories(VariableRateShading PRIVATE
        ext/glad/include
        ext/glm
)

target_link_libraries(VariableRateShading PRIVATE glfw)

find_package(OpenGL REQUIRED)
target_link_libraries(VariableRateShading PRIVATE OpenGL::GL)