add_executable(service main.cpp)

target_link_libraries(service ivshm)


# add_executable(statistic_ivshm_server statistic_ivshm_server.cc)

# target_link_libraries(statistic_ivshm_server ivshm)

add_executable(ivshm_server ivshm_server.cc)

target_link_libraries(ivshm_server ivshm)

# install(
#   TARGETS service
#   DESTINATION bin
# )
