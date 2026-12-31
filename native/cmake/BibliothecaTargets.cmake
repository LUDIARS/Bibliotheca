# bibliotheca_add_unit(<name> SOURCES … [LINK …])   静的ライブラリ bibliotheca_<name> (src/<name>)
# bibliotheca_add_test(<unit> <name> [LINK …])      tests/<unit>/test_<name>.cpp を ctest の <unit>.<name> にする
include_guard(GLOBAL)

function(bibliotheca_configure target)
  target_link_libraries(${target} PUBLIC ludiars_cxx_usage PRIVATE ludiars_cxx_warnings Lorica::boundary)
  target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}/src")
  ludiars_cxx_mark_warnings_compliant(${target})
  lorica_harden_target(${target})
endfunction()

function(bibliotheca_add_unit name)
  cmake_parse_arguments(PARSE_ARGV 1 unit "" "" "SOURCES;LINK")
  add_library(bibliotheca_${name} STATIC ${unit_SOURCES})
  bibliotheca_configure(bibliotheca_${name})
  target_link_libraries(bibliotheca_${name} PUBLIC ${unit_LINK})
endfunction()

function(bibliotheca_add_test unit name)
  cmake_parse_arguments(PARSE_ARGV 2 test "" "" "LINK")
  if(NOT BUILD_TESTING)
    return()
  endif()
  set(target "bibliotheca_test_${unit}_${name}")
  # TSan の抑制は、ライブラリに入れると参照されずに落ちるので、実行ファイルに直に入れる
  add_executable(${target} "${PROJECT_SOURCE_DIR}/tests/${unit}/test_${name}.cpp"
    "${PROJECT_SOURCE_DIR}/testing/sanitizer_notes.cpp")
  bibliotheca_configure(${target})
  target_link_libraries(${target} PRIVATE bibliotheca_${unit} bibliotheca_testing ${test_LINK})
  add_test(NAME ${unit}.${name} COMMAND ${target})
  set_tests_properties(${unit}.${name} PROPERTIES LABELS "${unit}" TIMEOUT 120)
endfunction()
