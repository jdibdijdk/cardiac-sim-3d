include(FetchContent)
set(FETCHCONTENT_QUIET ON)

# --- GLM (matemática) -------------------------------------------------------
FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG        1.0.1
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(glm)

# --- Catch2 (testes) --------------------------------------------------------
if(CARDIAC_BUILD_TESTS)
  FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

# --- Aplicativo gráfico: SDL2, glad, Dear ImGui, ImPlot, stb ----------------
if(CARDIAC_BUILD_APP)
  # SDL2: usa a instalação do sistema, se existir; senão compila a partir do código-fonte.
  find_package(SDL2 CONFIG QUIET)
  if(NOT TARGET SDL2::SDL2 AND NOT TARGET SDL2::SDL2-static)
    message(STATUS "SDL2 não encontrado no sistema; baixando e compilando (estático).")
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
      GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
      GIT_TAG        release-2.30.9
      GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(SDL2)
  endif()
  if(TARGET SDL2::SDL2)
    set(CARDIAC_SDL2_TARGET SDL2::SDL2)
  elseif(TARGET SDL2::SDL2-static)
    set(CARDIAC_SDL2_TARGET SDL2::SDL2-static)
  else()
    set(CARDIAC_SDL2_TARGET SDL2-static)
  endif()

  FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.9
    GIT_SHALLOW    TRUE)
  FetchContent_Declare(implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG        v0.16
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(imgui implot)

  add_library(glad STATIC third_party/glad/src/gl.c)
  target_include_directories(glad SYSTEM PUBLIC third_party/glad/include)

  add_library(imgui_sdl2_gl3 STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp)
  target_include_directories(imgui_sdl2_gl3 SYSTEM PUBLIC
    ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${implot_SOURCE_DIR})
  target_link_libraries(imgui_sdl2_gl3 PUBLIC ${CARDIAC_SDL2_TARGET})
  target_compile_definitions(imgui_sdl2_gl3 PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)

  add_library(stb_image_write INTERFACE)
  target_include_directories(stb_image_write SYSTEM INTERFACE third_party/stb)
endif()
