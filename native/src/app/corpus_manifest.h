// Domain: service-runtime
#pragma once
// Corpus (LUDIARS の入口のサービス) に渡す案内。貸出の画面の作りを JSON で宣言し、Corpus が描く
#include <portus/json.hpp>

#include <string_view>

namespace bibliotheca::app {

inline constexpr std::string_view kCorpusManifestPath = "/.well-known/corpus-service.json";

[[nodiscard]] const portus::Json& corpus_manifest();

} // namespace bibliotheca::app
