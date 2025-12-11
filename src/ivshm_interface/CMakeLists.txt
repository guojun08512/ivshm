aux_source_directory(${LIBIPC_PROJECT_DIR}/src/ivshm_interface SRC_FILES)
aux_source_directory(${LIBIPC_PROJECT_DIR}/src/ivshm_interface/lwrb SRC_FILES)
aux_source_directory(${LIBIPC_PROJECT_DIR}/src/ivshm_platform SRC_FILES)

file(GLOB HEAD_FILES
  ${LIBIPC_PROJECT_DIR}/include/ivshm_interface/*.h
  ${LIBIPC_PROJECT_DIR}/include/ivshm_interface/ringbuffer/*.h
  ${LIBIPC_PROJECT_DIR}/include/ivshm_interface/lwrb/*.h
  ${LIBIPC_PROJECT_DIR}/include/ivshm_interface/shm_mmap/*.h
  ${LIBIPC_PROJECT_DIR}/include/ivshm_platform/*.h
  ${LIBIPC_PROJECT_DIR}/include/ivshm_platform/interrupt/*.h
  ${LIBIPC_PROJECT_DIR}/include/ivshm_interface/utility/*.h)

if (BUILD_SHARED_LIBS)
  add_library(${PROJECT_NAME} SHARED ${SRC_FILES} ${HEAD_FILES})
  target_compile_definitions(${PROJECT_NAME}
    INTERFACE
      LIBRARY_SHARED_USING__
    PRIVATE
      LIBRARY_SHARED_BUILDING__)
else()
  add_library(${PROJECT_NAME} STATIC ${SRC_FILES} ${HEAD_FILES})
endif()

# set output directory
set_target_properties(${PROJECT_NAME}
	PROPERTIES
	ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
	LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

target_include_directories(${PROJECT_NAME}
  PUBLIC
    "$<BUILD_INTERFACE:${LIBIPC_PROJECT_DIR}/include>"
    "$<INSTALL_INTERFACE:include>"
  PRIVATE ${LIBIPC_PROJECT_DIR}/src
          $<$<BOOL:UNIX>:${LIBIPC_PROJECT_DIR}/src/ivshm_interface/ivshm_platform/linux>)

if(NOT MSVC)
  target_link_libraries(${PROJECT_NAME} PUBLIC
    ${CONAN_LIBS}
    $<$<NOT:$<STREQUAL:${CMAKE_SYSTEM_NAME},QNX>>:pthread>
    $<$<NOT:$<OR:$<STREQUAL:${CMAKE_SYSTEM_NAME},Windows>,$<STREQUAL:${CMAKE_SYSTEM_NAME},QNX>>>:rt>)
else()
target_link_libraries(${PROJECT_NAME} PUBLIC
  ${CONAN_LIBS}
)
endif()

install(TARGETS ${PROJECT_NAME}
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib)