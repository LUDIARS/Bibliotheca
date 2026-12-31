// Domain: native-foundation
// SQLite の WAL は、共有メモリの見出しを鍵なしで読み書きする。
// 2 つの写しと検査値で書きかけを見分け、中途半端に読んだら読み直す作りになっている。
// SQLite 自身も、この 2 つの関数を TSan の対象から外している (sqlite3.c の SQLITE_NO_TSAN)。
// 関数の中の memcpy は、その印では外れない。
#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
// NOLINTNEXTLINE(bugprone-reserved-identifier): TSan が決めた名前 (§C9.4)
extern "C" const char* __tsan_default_suppressions();
// NOLINTNEXTLINE(bugprone-reserved-identifier): TSan が決めた名前 (§C9.4)
extern "C" const char* __tsan_default_suppressions() {
    return "race:walIndexTryHdr\nrace:walIndexWriteHdr\n";
}
#endif
#endif
