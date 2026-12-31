bibliotheca_add_unit(intake
  SOURCES commands.cpp equipment_items.cpp importer.cpp signer.cpp
  LINK bibliotheca_runtime bibliotheca_store bibliotheca_support portus::web)
bibliotheca_add_test(intake equipment_import)
