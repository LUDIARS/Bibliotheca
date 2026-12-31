// Domain: service-runtime
#pragma once
// HTTP の入口。経路の表と、表に無い要求への応答と、すべての応答に付ける見出しを組み立てる
#include "app/api_routes.h"

#include <portus/http.hpp>
#include <portus/log.hpp>

#include <filesystem>
#include <string>

namespace bibliotheca::app {

struct ServiceOptions {
    std::string version; // /api/health が返す版
    int port = 0;
    std::filesystem::path public_dir; // 画面の部品 (アイコン、CSS、manifest)
    std::filesystem::path web_dir;    // C++ 版の画面の部品 (JS と、足した CSS)
    std::string cernere_url;          // ログインの入口のある Cernere
    std::string audience;             // このサービスの公開の URL。ログインの戻り先
    ApiOptions api;
};

// options.api が指すものは、サーバーより長く生きること。public_dir と web_dir
// の中身が欠けていれば例外
[[nodiscard]] portus::HttpServerOptions http_options(const ServiceOptions& options,
                                                     const portus::Logger& log);

} // namespace bibliotheca::app
