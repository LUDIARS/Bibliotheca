// Domain: holdings
#pragma once
// 本の書誌。中身は外 (OpenBD) が持ち、ここには控えだけを置く。鍵は要らない
#include <lapilli/sqlite.hpp>

#include <portus/json.hpp>
#include <portus/net.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace bibliotheca::master {

// 書誌 1 件。{isbn, title, author, publisher, cover} の JSON のまま持つ
// (控えた形をそのまま返すため)
struct BookMeta {
    portus::Json json;

    [[nodiscard]] const std::string& isbn() const { return json.at("isbn").as_string(); }
    [[nodiscard]] const std::string& title() const { return json.at("title").as_string(); }
};

// Node 版と同じ key。数字と X と空白だけを残す (ハイフンは落ち、空白は残る)
[[nodiscard]] std::string book_key(std::string_view isbn);

// OpenBD の応答から書誌を作る。載っていない本と、形の違う応答は nullopt
[[nodiscard]] std::optional<BookMeta> read_openbd_answer(std::string_view body,
                                                         std::string_view key);

// Thread-safety: thread-safe (database は、呼ぶ側が借りたものを渡す)
class BookMaster {
public:
    using Report = std::function<void(const std::string&)>;

    // cancel が立つと、待っている通信を打ち切る
    BookMaster(std::string openbd_url, portus::FetchCancelFlag cancel, Report report);

    // 控えがあれば返し、無ければ取りに行って控える。見つからないときと、届かないときは nullopt
    [[nodiscard]] std::optional<BookMeta> look_up(lapilli::sqlite::Database& database,
                                                  std::string_view isbn) const;

private:
    [[nodiscard]] std::optional<BookMeta> fetch(const std::string& key) const;

    std::string openbd_url_;
    portus::FetchCancelFlag cancel_;
    Report report_;
};

} // namespace bibliotheca::master
