cmake_minimum_required(VERSION 3.5)
project(RN-Praxis)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_library(ZeroMQ zmq REQUIRED)
include_directories(include) 
file(GLOB_RECURSE DISTRIBUTOR_SOURCES CONCE_DEPENDS "src/distributor/*.c")
file(GLOB_RECURSE WORKER_SOURCES CONCE_DEPENDS "src/worker/*.c")
file(GLOB_RECURSE COMMON_SOURCES CONCE_DEPENDS "src/common/*.c")

add_executable(zmq_distributor ${COMMON_SOURCES} ${DISTRIBUTOR_SOURCES})
target_compile_options(zmq_distributor PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(zmq_distributor PRIVATE zmq pthread)

add_executable(zmq_worker ${COMMON_SOURCES} ${WORKER_SOURCES})
target_compile_options(zmq_worker PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(zmq_worker PRIVATE zmq pthread)

# Packaging
set(CPACK_SOURCE_GENERATOR "TGZ")
set(CPACK_SOURCE_IGNORE_FILES 
    ${CMAKE_BINARY_DIR}
    /\\..*$
    \\.pdf$
    /build/
    /test/__pycache__
    \\.tar.gz$
)
set(CPACK_VERBATIM_VARIABLES YES)
include(CPack)
