cmake_minimum_required(VERSION 3.20)
project(dp_core VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenCV REQUIRED)

add_library(dp_core SHARED
    src/api.cpp
    src/engine.cpp
)

target_include_directories(dp_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(dp_core
    PRIVATE
        ${OpenCV_LIBS}
)

target_compile_definitions(dp_core PRIVATE DP_CORE_EXPORTS)

if(MSVC)
    target_compile_options(dp_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(dp_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS dp_core
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

install(DIRECTORY include/ DESTINATION include)
