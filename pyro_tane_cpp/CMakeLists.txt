cmake_minimum_required(VERSION 3.15)
project(pyro_cpp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(pyro_core
        src/model.cpp
        src/pli.cpp
        src/sample.cpp
        src/strategy.cpp
        src/profiling_context.cpp
        src/search_space.cpp)
target_include_directories(pyro_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(pyro_core PRIVATE -Wall -Wextra)

add_executable(pyro src/main.cpp)
target_link_libraries(pyro PRIVATE pyro_core)

add_executable(tane src/tane.cpp)
target_link_libraries(tane PRIVATE pyro_core)

enable_testing()
add_test(NAME smoke COMMAND pyro --input ${CMAKE_CURRENT_SOURCE_DIR}/testdata/person.csv --max-fd-error 0.2 --max-ucc-error 0.1)
add_test(NAME tane_smoke COMMAND tane --input ${CMAKE_CURRENT_SOURCE_DIR}/testdata/person.csv --max-fd-error 0.2 --max-ucc-error 0.1)
