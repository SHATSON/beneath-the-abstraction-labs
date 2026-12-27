# app/CMakeLists.txt
add_executable(app main.c)
target_link_libraries(app PRIVATE vecmath)   # brings vecmath's PUBLIC include dir and -lm

# tests/CMakeLists.txt
add_executable(test_vec test_vec.c)
target_link_libraries(test_vec PRIVATE vecmath)
add_test(NAME vec_len_345 COMMAND test_vec)
