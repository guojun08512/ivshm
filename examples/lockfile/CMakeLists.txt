add_executable(lockfile lockfile.cc)

target_link_libraries(lockfile ivshm)

# install(
#   TARGETS fibonacci
#   DESTINATION bin
# )
