cmake_minimum_required(VERSION 3.16)
project(TaskScheduler VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(task_scheduler_lib STATIC
    src/scheduler.cpp
    src/worker.cpp
)

target_include_directories(task_scheduler_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(task_scheduler_lib PUBLIC cxx_std_20)

find_package(Threads REQUIRED)
target_link_libraries(task_scheduler_lib PUBLIC Threads::Threads)

add_executable(task_scheduler src/main.cpp)
target_link_libraries(task_scheduler PRIVATE task_scheduler_lib)

add_executable(test_runner tests/test_main.cpp)
target_link_libraries(test_runner PRIVATE task_scheduler_lib)
target_include_directories(test_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(benchmark_runner benchmarks/benchmark_main.cpp)
target_link_libraries(benchmark_runner PRIVATE task_scheduler_lib)
target_include_directories(benchmark_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

enable_testing()
add_test(NAME TaskSchedulerTests COMMAND test_runner)

install(TARGETS task_scheduler_lib
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(DIRECTORY include/task_scheduler
    DESTINATION include
)

message(STATUS "")
message(STATUS "=== Task Scheduler Build Configuration ===")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "")
