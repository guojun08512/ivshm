project(pub)

file(GLOB SRC_FILES ./*.cpp)

add_executable(${PROJECT_NAME} ${SRC_FILES} )

target_link_libraries(${PROJECT_NAME} ivshm)

# install(
#   TARGETS ${PROJECT_NAME}
#   DESTINATION bin
# )
