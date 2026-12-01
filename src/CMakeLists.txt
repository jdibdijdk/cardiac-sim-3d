# --- Modelo fisiológico (C++ puro, sem dependência gráfica) -----------------
add_library(cardiac_model STATIC
  model/types.cpp
  model/rhythm.cpp
  model/ecg.cpp
  model/hemodynamics.cpp
  model/simulation.cpp)
target_include_directories(cardiac_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
cardiac_set_options(cardiac_model)

add_executable(model_cli ${PROJECT_SOURCE_DIR}/tools/model_cli.cpp)
target_link_libraries(model_cli PRIVATE cardiac_model)
cardiac_set_options(model_cli)
