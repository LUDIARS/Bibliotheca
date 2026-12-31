bibliotheca_add_unit(app
  SOURCES api_routes.cpp corpus_manifest.cpp screen_routes.cpp service.cpp
  LINK bibliotheca_access bibliotheca_delegation bibliotheca_ledger
    bibliotheca_screens bibliotheca_support)
bibliotheca_add_test(app service)
if(BUILD_TESTING)
  target_compile_definitions(bibliotheca_test_app_service PRIVATE
    BIBLIOTHECA_REPOSITORY_DIR="${PROJECT_SOURCE_DIR}/.." BIBLIOTHECA_APP_VERSION="${PROJECT_VERSION}")
endif()

add_executable(bibliotheca_server main.cpp)
set_target_properties(bibliotheca_server PROPERTIES OUTPUT_NAME bibliotheca-server)
bibliotheca_configure(bibliotheca_server)
target_link_libraries(bibliotheca_server PRIVATE bibliotheca_app bibliotheca_intake bibliotheca_runtime bibliotheca_transfer)
if(WIN32)
  target_sources(bibliotheca_server PRIVATE windows/utf8_code_page.manifest)
endif()
target_compile_definitions(bibliotheca_server PRIVATE BIBLIOTHECA_APP_VERSION="${PROJECT_VERSION}")
