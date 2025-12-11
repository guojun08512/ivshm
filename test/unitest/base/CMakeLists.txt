file(GLOB_RECURSE ALL_PINECONE_TEST_FILES "./*.cc")

set(ALL_PINECONE_TEST_LIBS rt dl pthread GTest::GTest GTest::Main)

foreach (TEST_EXECUTABLE ${ALL_PINECONE_TEST_FILES})
    get_filename_component(FILENAME_WITH_EXT ${TEST_EXECUTABLE} NAME)
    string(REGEX REPLACE "\\.[^.]*$" "" FILENAME_WITHOUT_EXT ${FILENAME_WITH_EXT})
    add_executable(${FILENAME_WITHOUT_EXT} ${TEST_EXECUTABLE})
    target_link_libraries(${FILENAME_WITHOUT_EXT} ivshm ${CONAN_LIBS})
    add_test(NAME ${FILENAME_WITHOUT_EXT} COMMAND ${FILENAME_WITHOUT_EXT})
endforeach ()
