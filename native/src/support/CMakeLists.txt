bibliotheca_add_unit(support
  SOURCES command_options.cpp ed25519_key.cpp environment.cpp file_text.cpp path_text.cpp utc_time.cpp
  LINK portus::portus OpenSSL::Crypto)
bibliotheca_add_test(support expected)
bibliotheca_add_test(support support_concepts)
bibliotheca_add_test(support command_options)
bibliotheca_add_test(support utc_time)
