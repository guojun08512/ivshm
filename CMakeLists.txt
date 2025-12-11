cmake_minimum_required(VERSION 3.12)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
project(ivshm)

include(${CMAKE_BINARY_DIR}/conanbuildinfo.cmake)
conan_basic_setup()

set(SHM_SERVICE_RELEASE_VERSION ${SHM_SERVICE_VERSION_MAJOR}.${SHM_SERVICE_VERSION_MINOR}.${SHM_SERVICE_VERSION_PATCH})
if(NOT DEFINED SHM_SERVICE_VERSION_PRERELEASE)
    set(SHM_SERVICE_VERSION ${SHM_SERVICE_RELEASE_VERSION})
else()
    set(SHM_SERVICE_VERSION ${SHM_SERVICE_RELEASE_VERSION}-${SHM_SERVICE_VERSION_PRERELEASE})
endif()
if(DEFINED SHM_SERVICE_VERSION_BUILD)
    set(SHM_SERVICE_VERSION ${SHM_SERVICE_VERSION}+${SHM_SERVICE_VERSION_BUILD})
endif()

find_package(Git QUIET)
if(GIT_FOUND)

#获取最近一次commit的hash值
set(SHM_SERVICE_LATEST_COMMIT_HASH "")
execute_process(
    COMMAND ${GIT_EXECUTABLE} log -1 --pretty=format:%H
    OUTPUT_VARIABLE SHM_SERVICE_LATEST_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

#git 分支名称
set(SHM_SERVICE_BRANCH_NAME "")
execute_process(
    COMMAND ${GIT_EXECUTABLE} symbolic-ref --short -q HEAD
    OUTPUT_VARIABLE SHM_SERVICE_BRANCH_NAME
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
endif()

#编译时间
set(SHM_SERVICE_COMPILE_TIME "")
execute_process(
    COMMAND date
    OUTPUT_VARIABLE SHM_SERVICE_COMPILE_TIME
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

#编译用户名
set(SHM_SERVICE_BUILD_USERNAME "")
execute_process(
    COMMAND whoami
    OUTPUT_VARIABLE SHM_SERVICE_BUILD_USERNAME
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

configure_file (
  ${PROJECT_SOURCE_DIR}/shm_service_version.h.ini
  ${PROJECT_BINARY_DIR}/shm_service_version.h
)

# set and add some build flag
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${MASK_DDS_COMPILE_WARNING_FLAGS}")

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
endif()

set(PROJECT_NAME ivshm)

include_directories(include)
include_directories(include/ivshm_interface)
include_directories(${CMAKE_BINARY_DIR})
include(cmake/SHM_SERVERCompileOptions.cmake)

# define some variant
set(SHM_SERVICE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

# add unitest and demo
add_subdirectory(debian)
add_subdirectory(src)
add_subdirectory(examples)
add_subdirectory(test)

if (NOT MSVC)
add_custom_target(copy_compile_commands
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_BINARY_DIR}/compile_commands.json
        ${CMAKE_SOURCE_DIR}/compile_commands.json
    COMMENT "Copying compile_commands.json to source directory"
)

add_dependencies(${PROJECT_NAME} copy_compile_commands)
endif()
