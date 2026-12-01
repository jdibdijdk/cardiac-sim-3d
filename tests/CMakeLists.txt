include(Catch)

add_executable(cardiac_tests
  model_test.cpp
  geometry_test.cpp)
target_link_libraries(cardiac_tests PRIVATE cardiac_model cardiac_geometry Catch2::Catch2WithMain)
cardiac_set_options(cardiac_tests)
catch_discover_tests(cardiac_tests)

# Testes das partículas de sangue (não dependem de OpenGL, apenas da lógica de fluxo).
add_executable(cardiac_particle_tests
  particles_test.cpp
  ${PROJECT_SOURCE_DIR}/src/render/flow_particles.cpp)
target_include_directories(cardiac_particle_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(cardiac_particle_tests PRIVATE cardiac_model cardiac_geometry Catch2::Catch2WithMain)
cardiac_set_options(cardiac_particle_tests)
catch_discover_tests(cardiac_particle_tests)
