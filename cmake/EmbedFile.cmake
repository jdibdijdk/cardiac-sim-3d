# Converte um arquivo binário em um array C++ (gerado na configuração do CMake).
# Uso: cardiac_embed_file(<entrada> <saida.inc> <simbolo>)
function(cardiac_embed_file input output symbol)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${input}")
  if(EXISTS "${output}" AND NOT "${input}" IS_NEWER_THAN "${output}")
    return()
  endif()
  file(READ "${input}" hex_content HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex_content}")
  string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],))" "\\1\n" bytes "${bytes}")
  file(WRITE "${output}"
    "// Arquivo gerado automaticamente por cmake/EmbedFile.cmake. Não edite.\n"
    "static const unsigned char ${symbol}[] = {\n${bytes}\n};\n"
    "static const unsigned long ${symbol}_size = sizeof(${symbol});\n")
endfunction()
