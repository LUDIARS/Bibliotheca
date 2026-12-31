bibliotheca_add_unit(transfer
  SOURCES commands.cpp work_folder.cpp
  LINK bibliotheca_store bibliotheca_support portus::portus)
bibliotheca_add_test(transfer data_transfer)
