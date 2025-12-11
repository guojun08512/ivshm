cmake_minimum_required (VERSION 3.16)

add_subdirectory(ivshm_interface)

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/ivshm_interface DESTINATION include)
install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/ivshm_platform DESTINATION include)