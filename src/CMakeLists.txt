# --- Modelo fisiológico (C++ puro, sem dependência gráfica) -----------------
add_library(cardiac_model STATIC
  model/types.cpp
  model/rhythm.cpp
  model/ecg.cpp
  model/hemodynamics.cpp
  model/simulation.cpp)
target_include_directories(cardiac_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
cardiac_set_options(cardiac_model)

# --- Geometria procedural do coração (sem dependência gráfica) -------------
add_library(cardiac_geometry STATIC
  geometry/anatomy.cpp
  geometry/surface_nets.cpp
  geometry/heart_mesh.cpp)
target_include_directories(cardiac_geometry PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cardiac_geometry PUBLIC cardiac_model glm::glm)
find_package(Threads REQUIRED)
target_link_libraries(cardiac_geometry PUBLIC Threads::Threads)
cardiac_set_options(cardiac_geometry)

# Ferramenta de depuração: fatias 2D do campo de distância (PNG).
if(CARDIAC_BUILD_APP)
  add_executable(geometry_slices ${PROJECT_SOURCE_DIR}/tools/geometry_slices.cpp)
  target_link_libraries(geometry_slices PRIVATE cardiac_geometry stb_image_write)
  cardiac_set_options(geometry_slices)
endif()

add_executable(model_cli ${PROJECT_SOURCE_DIR}/tools/model_cli.cpp)
target_link_libraries(model_cli PRIVATE cardiac_model)
cardiac_set_options(model_cli)

# --- Aplicativo gráfico -----------------------------------------------------
if(CARDIAC_BUILD_APP)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/generated)
  cardiac_embed_file(${PROJECT_SOURCE_DIR}/third_party/fonts/Roboto-Medium.ttf
                     ${CMAKE_BINARY_DIR}/generated/font_roboto.inc kRobotoMedium)

  add_executable(cardiac_sim
    app/main.cpp
    app/app.cpp
    render/gl_utils.cpp
    render/heart_renderer.cpp
    render/flow_particles.cpp
    ui/ui.cpp)
  target_include_directories(cardiac_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
  target_link_libraries(cardiac_sim PRIVATE cardiac_model cardiac_geometry glad imgui_sdl2_gl3 stb_image_write ${CARDIAC_SDL2_TARGET})
  if(TARGET SDL2::SDL2main)
    target_link_libraries(cardiac_sim PRIVATE SDL2::SDL2main)
  endif()
  cardiac_set_options(cardiac_sim)
endif()
