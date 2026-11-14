cmake_minimum_required(VERSION 3.16)
project(rtsync VERSION 0.1.0 LANGUAGES C)

# ---------------------------------------------------------------------
# Language: C11, no compiler extensions
# ---------------------------------------------------------------------
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Default to a Debug build when none is given (keeps -g for the debugger)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif ()

# ---------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------
option(RTSYNC_WERROR "Treat compiler warnings as errors" ON)

# ---------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------
find_package(Threads REQUIRED)

# ---------------------------------------------------------------------
# The library: librtsync.a
# Sources are listed explicitly (no glob) so that adding a file shows
# up as a change in Git.
# ---------------------------------------------------------------------
add_library(rtsync STATIC
        src/rtsync_common.c
        src/rtsync_mutex.c
        src/rtsync_sem.c
        src/rtsync_queue.c
        src/rtsync_barrier.c
        src/rtsync_rwlock.c
        src/rtsync_pool.c

        src/rtsync_internal.h
        include/rtsync/rtsync.h
        include/rtsync/rtsync_common.h
        include/rtsync/rtsync_mutex.h
        include/rtsync/rtsync_sem.h
        include/rtsync/rtsync_queue.h
        include/rtsync/rtsync_barrier.h
        include/rtsync/rtsync_rwlock.h
        include/rtsync/rtsync_pool.h
)

# Public headers (include/) are visible to users of the library.
# src/ holds the private headers and stays hidden.
target_include_directories(rtsync
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Expose the POSIX functions we need (clocks, timed locks) on glibc
target_compile_definitions(rtsync PRIVATE _GNU_SOURCE)

target_compile_options(rtsync PRIVATE -Wall -Wextra)
if (RTSYNC_WERROR)
    target_compile_options(rtsync PRIVATE -Werror)
endif ()

target_link_libraries(rtsync PUBLIC Threads::Threads)

enable_testing()

add_executable(test_mutex tests/test_mutex.c)
target_link_libraries(test_mutex PRIVATE rtsync Threads::Threads)
add_test(NAME test_mutex COMMAND test_mutex)

add_executable(test_sem tests/test_sem.c)
target_link_libraries(test_sem PRIVATE rtsync Threads::Threads)
add_test(NAME test_sem COMMAND test_sem)

add_executable(test_rwlock tests/test_rwlock.c)
target_link_libraries(test_rwlock PRIVATE rtsync Threads::Threads)
add_test(NAME test_rwlock COMMAND test_rwlock)

add_executable(test_barrier tests/test_barrier.c)
target_link_libraries(test_barrier PRIVATE rtsync Threads::Threads)
add_test(NAME test_barrier COMMAND test_barrier)

add_executable(test_queue tests/test_queue.c)
target_link_libraries(test_queue PRIVATE rtsync Threads::Threads)
add_test(NAME test_queue COMMAND test_queue)

add_executable(test_pool tests/test_pool.c)
target_link_libraries(test_pool PRIVATE rtsync Threads::Threads)
add_test(NAME test_pool COMMAND test_pool)

add_executable(test_common tests/test_common.c)
target_link_libraries(test_common PRIVATE rtsync Threads::Threads)
add_test(NAME test_common COMMAND test_common)


# Usage Examples
option(RTSYNC_BUILD_EXAMPLES "Build usage examples" ON)
if (RTSYNC_BUILD_EXAMPLES)
    add_executable(example_sensor_pipeline examples/example_sensor_pipeline.c)
    target_link_libraries(example_sensor_pipeline PRIVATE rtsync Threads::Threads)
    add_executable(example_control_loop examples/example_control_loop.c)
    target_link_libraries(example_control_loop PRIVATE rtsync Threads::Threads)
endif ()


# Quantitative Benchmarks
option(RTSYNC_BUILD_BENCHMARKS "Build benchmarks" ON)
if (RTSYNC_BUILD_BENCHMARKS)
    add_executable(bench_sync bench/bench_sync.c)
    target_link_libraries(bench_sync PRIVATE rtsync Threads::Threads)
    add_executable(bench_queue bench/bench_queue.c)
    target_link_libraries(bench_queue PRIVATE rtsync Threads::Threads)
endif ()