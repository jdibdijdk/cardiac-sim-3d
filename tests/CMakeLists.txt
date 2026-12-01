include(Catch)

add_executable(cardiac_tests
  model_test.cpp)
target_link_libraries(cardiac_tests PRIVATE cardiac_model Catch2::Catch2WithMain)
cardiac_set_options(cardiac_tests)
catch_discover_tests(cardiac_tests)
