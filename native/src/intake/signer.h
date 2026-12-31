// Domain: executive-equipment-import
#pragma once
// 執行役員が Concordia に書いた指示を確かめ、用意した一覧に署名する。手元で動かす道具で、HTTP
// の口は持たない
#include "support/ed25519_key.h"
#include "support/expected.h"

#include <portus/json.hpp>

#include <cstdint>
#include <functional>
#include <string>

namespace bibliotheca::intake {

// Concordia の path を読む。読めなければ失敗
using ReadEvidence = std::function<support::Expected<portus::Json>(const std::string& path)>;

// この端末の Concordia だけを読む。ほかの行き先なら失敗
[[nodiscard]] support::Expected<ReadEvidence> local_concordia(const std::string& url);

struct SigningRequest {
    portus::Json items;
    std::string session;
    double message_id = 0; // 指示の番号。1 以上の整数
    std::int64_t now = 0;  // 秒
};

// {payload, signature} (どちらも base64)。24 時間だけ取り込める
[[nodiscard]] support::Expected<portus::Json> sign_equipment_import(const SigningRequest& request,
                                                                    const support::Ed25519Key& key,
                                                                    const ReadEvidence& read);

} // namespace bibliotheca::intake
