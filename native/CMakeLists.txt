# Bibliotheca の C++ 版。計画は spec/plan/cpp-port.md
#   cmake --preset verify && cmake --build --preset verify && ctest --preset verify
cmake_minimum_required(VERSION 3.24)

# 版は /api/health と Corpus の案内が返す。Node 版の server/corpus.ts と揃える
project(bibliotheca_native VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(WIN32)
  set(LUDIARS_CXX_MSVC_CONFORMANCE ON)
endif()
include(cmake/LudiarsCxxBaseline.cmake)
include(cmake/dependencies.cmake)
include(cmake/BibliothecaTargets.cmake)
include(CTest)

if(BUILD_TESTING)
  add_subdirectory(testing)
endif()
add_subdirectory(src/support)
add_subdirectory(src/store)
add_subdirectory(src/runtime)
add_subdirectory(src/master)
add_subdirectory(src/access)
add_subdirectory(src/delegation)
add_subdirectory(src/ledger)
add_subdirectory(src/intake)
add_subdirectory(src/transfer)
add_subdirectory(src/qr)
add_subdirectory(src/screens)
add_subdirectory(src/app)

ludiars_cxx_check_targets(PREFIX bibliotheca_ MODE WARNING)
