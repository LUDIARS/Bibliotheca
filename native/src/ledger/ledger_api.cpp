// Domain: holdings
#include "ledger/ledger_api.h"

#include "ledger/item_handlers.h"
#include "ledger/loan_handlers.h"

#include <array>

namespace bibliotheca::ledger {
namespace {

constexpr std::array<LedgerRouteView, 15> kRoutes{{
    {.method = "GET", .path = "/me", .handle = show_me},
    {.method = "GET", .path = "/items/lookup", .handle = look_up_item},
    {.method = "GET", .path = "/items/equipment", .handle = list_equipment_items},
    {.method = "POST", .path = "/items/equipment", .handle = refuse_equipment},
    {.method = "POST", .path = "/items/equipment/bulk", .handle = refuse_equipment},
    {.method = "GET", .path = "/items/books", .handle = list_books},
    {.method = "POST", .path = "/items/books", .handle = register_book, .is_admin_only = true},
    {.method = "POST", .path = "/items/books/bulk", .handle = warm_books, .is_admin_only = true},
    {.method = "GET", .path = "/loans/open", .handle = list_open},
    {.method = "GET", .path = "/loans/mine", .handle = list_mine},
    {.method = "POST", .path = "/loans", .handle = create_loan},
    {.method = "POST", .path = "/loans/{id}/return", .handle = return_loan, .is_admin_only = true},
    {.method = "POST", .path = "/returns/token", .handle = issue_return_qr},
    {.method = "POST", .path = "/returns/lookup", .handle = look_up_return, .is_admin_only = true},
    {.method = "POST", .path = "/returns/confirm", .handle = confirm_return, .is_admin_only = true},
}};

} // namespace

std::span<const LedgerRouteView> ledger_routes() { return kRoutes; }

const LedgerRouteView* find_ledger_route(std::string_view method, std::string_view path) {
    for (const LedgerRouteView& route : kRoutes)
        if (route.method == method && route.path == path) return &route;
    return nullptr;
}

} // namespace bibliotheca::ledger
