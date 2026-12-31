bibliotheca_add_unit(delegation
  SOURCES cernere_authority.cpp delegated_request.cpp
  LINK bibliotheca_access bibliotheca_support portus::web)
bibliotheca_add_test(delegation delegated_request)
