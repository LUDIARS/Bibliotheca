# テストの枠は Lapilli の lapilli/test/check.hpp と、その main。ここには一時フォルダと、試験用の署名だけを足す
add_library(bibliotheca_testing STATIC
  "${BIBLIOTHECA_LAPILLI_NATIVE}/src/test/main.cpp" paseto_token.cpp temp_folder.cpp)
bibliotheca_configure(bibliotheca_testing)
target_include_directories(bibliotheca_testing PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}" "${BIBLIOTHECA_LAPILLI_NATIVE}/include")
target_link_libraries(bibliotheca_testing PUBLIC bibliotheca_support portus::portus)
