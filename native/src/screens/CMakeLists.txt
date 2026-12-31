bibliotheca_add_unit(screens
  SOURCES item_screen.cpp loan_screen.cpp page.cpp panel_screen.cpp
  LINK bibliotheca_access bibliotheca_ledger bibliotheca_qr bibliotheca_store portus::portus)
bibliotheca_add_test(screens screens)
if(BUILD_TESTING)
  target_link_libraries(bibliotheca_test_screens_screens PRIVATE bibliotheca_app) # 本物の宣言で確かめる
endif()
