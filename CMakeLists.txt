cmake_minimum_required(VERSION 3.14)
project(VirtualMemorySimulator CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(VirtualMemory STATIC
        src/PhysicalMemory.cpp
        src/VirtualMemory.cpp)
target_include_directories(VirtualMemory PUBLIC src)

add_executable(Demo demo/Demo.cpp)
target_link_libraries(Demo PRIVATE VirtualMemory)

enable_testing()
foreach(test SimpleTest EdgeCaseTest StressTest)
    add_executable(${test} tests/${test}.cpp)
    target_link_libraries(${test} PRIVATE VirtualMemory)
    add_test(NAME ${test} COMMAND ${test})
endforeach()
