add_executable(client main.cpp)

target_link_libraries(client ivshm)

# add_executable(statistic_ivshm_client statistic_ivshm_client.cc)

# target_link_libraries(statistic_ivshm_client ivshm)
add_executable(ivshm_client ivshm_client.cc)
target_link_libraries(ivshm_client ivshm)

install(
  TARGETS client
  DESTINATION bin
)
