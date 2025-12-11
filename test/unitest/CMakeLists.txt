add_subdirectory(base)
add_subdirectory(other)

include_directories("${PROJECT_SOURCE_DIR}/shared")
include_directories(${CMAKE_BINARY_DIR})

file(GLOB_RECURSE test_SRCS
  "base/*.cc"
)

add_executable(ivshm_unitest main.cc ${test_SRCS})
target_link_libraries(ivshm_unitest ivshm ${CONAN_LIBS})

install(TARGETS ivshm_unitest
        DESTINATION ${PROJECT_BINARY_DIR}
        )