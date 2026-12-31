// Domain: service-runtime
#pragma once
// だれの要求か。Cernere が署名した token か、GLAB から委譲された 1 回分の許可で決まる
#include <optional>
#include <string>

namespace bibliotheca::access {

struct Identity {
    std::string user_id;
    std::string role;
    std::optional<std::string> display_name;
    bool is_admin = false; // 返却と所蔵の登録ができる人 (BIBLIOTHECA_ADMIN_IDS)
};

} // namespace bibliotheca::access
