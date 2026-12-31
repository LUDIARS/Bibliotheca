bibliotheca_add_unit(store
  SOURCES connection_pool.cpp database.cpp holdings.cpp loans.cpp return_tokens.cpp schema.cpp
  LINK bibliotheca_support lapilli::sqlite)
bibliotheca_add_test(store schema)
bibliotheca_add_test(store loans)
bibliotheca_add_test(store return_tokens)
bibliotheca_add_test(store holdings)
