// Domain: screens
#pragma once
// 画面の口。外枠 (/ と /labels と /declarative.html) は誰にでも返し、中身 (/screen/*) は
// 会員にだけ、HTML の断片で返す。台帳を変える操作は、画面の JS が /api の口を呼ぶ
#include "app/api_routes.h"

#include <portus/http.hpp>

#include <string>
#include <vector>

namespace bibliotheca::app {

struct ScreenOptions {
    std::string cernere_url;
    std::string audience;
};

// api が指すものは、サーバーより長く生きること
[[nodiscard]] std::vector<portus::RouteDef> screen_routes(const ScreenOptions& options,
                                                          const ApiOptions& api);

} // namespace bibliotheca::app
