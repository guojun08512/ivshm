cmake_minimum_required(VERSION 3.5)
project(ivshm-doc)

find_package(Doxygen)

if(NOT DOXYGEN_FOUND)
    MESSAGE(STATUS "No Doxygen found. Documentation won't be built")
else()
    list(APPEND DOXYGEN_IMAGES ${CMAKE_CURRENT_LIST_DIR}/../*)

    string(APPEND DOXYGEN_INPUT_FILES
        ${CMAKE_CURRENT_LIST_DIR}/../README.md " "
        ${CMAKE_CURRENT_LIST_DIR}/../CHANGELOG.md " "
        ${CMAKE_CURRENT_LIST_DIR}/../include/ " "
    )

    message(STATUS "DOXYGEN_IMAGES: ${DOXYGEN_IMAGES}")
    message(STATUS "DOXYGEN_INPUT_FILES: ${DOXYGEN_INPUT_FILES}")

    configure_file(Doxyfile.zh-cn.in Doxyfile.zh-cn @ONLY)

    file(GLOB DOXYFILES ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile*)

    add_custom_target(doc)
    add_custom_command(TARGET doc
        COMMAND mkdir -p ${CMAKE_CURRENT_BINARY_DIR}/html/zh-cn/images/
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.zh-cn
        COMMAND ${CMAKE_COMMAND} -E copy ${DOXYGEN_IMAGES} ${CMAKE_CURRENT_BINARY_DIR}/html/zh-cn/images/
        COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/html
        DEPENDS ${DOXYGEN_INPUT_FILES} ${DOXYGEN_IMAGES} ${DOXYFILES}
        WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/../
    )
endif()
