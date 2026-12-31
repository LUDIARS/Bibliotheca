// Domain: service-runtime
#include "app/corpus_manifest.h"

namespace bibliotheca::app {
namespace {

// 並びも値も Node 版 (server/corpus.ts) と同じ。version は native/CMakeLists.txt の版と揃える
// clang-format off
constexpr std::string_view kManifest = R"json({
  "service": "bibliotheca",
  "displayName": "Bibliotheca 貸出台帳",
  "version": "0.1.0",
  "corpusApi": 2,
  "health": "/api/health",
  "auth": "cernere-project-token",
  "cernereProjectKey": "bibliotheca",
  "data": [
    {
      "id": "loans-open",
      "path": "/api/loans/open",
      "scope": "local",
      "title": "貸出中"
    },
    {
      "id": "loans-mine",
      "path": "/api/loans/mine",
      "scope": "local",
      "title": "自分の貸出"
    },
    {
      "id": "loans",
      "path": "/api/loans",
      "scope": "local",
      "title": "貸出"
    },
    {
      "id": "loan-return",
      "path": "/api/loans/:id/return",
      "scope": "local",
      "title": "返却"
    }
  ],
  "panels": [
    {
      "id": "loans",
      "kind": "declarative",
      "title": "貸出台帳",
      "icon": "📚",
      "ui": {
        "descriptorVersion": 1,
        "title": "蔵書・機材 貸出",
        "sections": [
          {
            "title": "貸出",
            "components": [
              {
                "type": "form",
                "submit": {
                  "dataId": "loans",
                  "method": "POST",
                  "success": "貸出を記録しました"
                },
                "fields": [
                  {
                    "name": "source",
                    "label": "種別",
                    "input": "select",
                    "required": true,
                    "options": [
                      {
                        "label": "本 (ISBN)",
                        "value": "book"
                      },
                      {
                        "label": "機材 (QR)",
                        "value": "equipment"
                      }
                    ]
                  },
                  {
                    "name": "external_key",
                    "label": "ISBN / QR コード",
                    "input": "text",
                    "required": true
                  },
                  {
                    "name": "due_at",
                    "label": "返却期限",
                    "input": "date"
                  },
                  {
                    "name": "note",
                    "label": "メモ",
                    "input": "text",
                    "maxLength": 200
                  }
                ]
              }
            ]
          },
          {
            "title": "貸出中",
            "components": [
              {
                "type": "list",
                "dataSource": "loans-open",
                "itemsPath": "items",
                "itemKey": "id",
                "empty": "貸出中の物品はありません",
                "item": {
                  "title": "{label}",
                  "subtitle": "{external_key} ・ {borrowed_at|datetime}",
                  "meta": "{borrower_display_name}",
                  "actions": [
                    {
                      "label": "返却",
                      "dataId": "loan-return",
                      "method": "POST",
                      "params": {
                        "id": "{id}"
                      },
                      "confirm": "返却済みにしますか?",
                      "success": "返却しました",
                      "requires": "admin"
                    }
                  ]
                }
              }
            ]
          },
          {
            "title": "自分の貸出",
            "components": [
              {
                "type": "list",
                "dataSource": "loans-mine",
                "itemsPath": "items",
                "itemKey": "id",
                "empty": "借りている物品はありません",
                "item": {
                  "title": "{label}",
                  "subtitle": "{external_key} ・ {borrowed_at|datetime}"
                }
              }
            ]
          }
        ]
      }
    }
  ]
})json";
// clang-format on

} // namespace

const portus::Json& corpus_manifest() {
    static const portus::Json manifest = portus::Json::parse(kManifest);
    return manifest;
}

} // namespace bibliotheca::app
