bibliotheca_add_unit(ledger
  SOURCES item_handlers.cpp ledger_api.cpp loan_handlers.cpp loan_view.cpp reply.cpp
  LINK bibliotheca_access bibliotheca_master bibliotheca_store bibliotheca_support)
