#include "kv/application.h"
#include "kv/key_value_store.h"
#include "kv/transaction.h"

#include <atomic>
#include <chrono>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "test_framework.h"

namespace {

using kv::Application;
using kv::KeyValueStore;
using kv::Transaction;

void fill(KeyValueStore& store, const std::vector<std::pair<std::string, std::string>>& entries) {
    for (const auto& entry : entries) {
        store.set(entry.first, entry.second);
    }
}

std::string run_app(Application& app, const std::string& input) {
    std::istringstream in(input);
    std::ostringstream out;
    app.run(in, out);
    return out.str();
}

// Strip the banner so the tests compare only command responses.
std::string run_app_body(Application& app, const std::string& input) {
    const std::string full = run_app(app, input);
    const std::string banner = "In-memory key-value store. Type HELP for commands.\n";
    if (full.compare(0, banner.size(), banner) == 0) {
        return full.substr(banner.size());
    }
    return full;
}

// ---------------------------------------------------------------------------
// 1. Transaction buffer semantics.
// ---------------------------------------------------------------------------
void test_transaction_buffer() {
    KeyValueStore store;
    fill(store, {{"a", "1"}, {"b", "2"}});

    testfw::check_eq(store.set("", "x"), false, "store rejects empty key");

    Transaction tx;
    testfw::check_eq(tx.set("", "x"), false, "transaction rejects empty key");
    testfw::check(tx.empty(), "transaction still empty after rejected set");

    testfw::check_eq(tx.set("c", "3"), true, "set new key accepted");
    testfw::check_eq(tx.set("a", "10"), true, "overwrite existing key accepted");
    testfw::check(!tx.empty(), "transaction non-empty after set");

    testfw::check_eq(tx.get("a", store), std::optional<std::string>{"10"}, "get sees buffered value");
    testfw::check_eq(tx.get("b", store), std::optional<std::string>{"2"}, "get sees store for untouched key");
    testfw::check_eq(tx.get("zzz", store), std::optional<std::string>{}, "get of missing key is nullopt");

    testfw::check_eq(tx.contains("a", store), true, "contains buffered key");
    testfw::check_eq(tx.contains("c", store), true, "contains newly added key");
    testfw::check_eq(tx.contains("zzz", store), false, "contains missing key");

    testfw::check_eq(tx.keys(store), std::vector<std::string>{"a", "b", "c"}, "keys merged and sorted");
    testfw::check_eq(tx.size(store), std::size_t{3}, "size counts merged view");

    testfw::check_eq(tx.remove("b", store), true, "remove existing store key returns true");
    testfw::check_eq(tx.get("b", store), std::optional<std::string>{}, "removed key invisible");
    testfw::check_eq(tx.contains("b", store), false, "removed key not contained");

    testfw::check_eq(tx.remove("c", store), true, "remove buffered set returns true");
    testfw::check_eq(tx.get("c", store), std::optional<std::string>{}, "buffered-then-removed invisible");

    testfw::check_eq(tx.remove("nope", store), false, "remove missing key returns false");
    testfw::check_eq(tx.contains("nope", store), false, "missing key still not contained");

    const auto& changes = tx.changes();
    testfw::check_eq(changes.size(), std::size_t{4}, "changes map size");
    testfw::check(changes.at("a") == std::optional<std::string>{"10"}, "changes records a=10");
    testfw::check(changes.at("b") == std::optional<std::string>{}, "changes records b deleted");
    testfw::check(changes.at("c") == std::optional<std::string>{}, "changes records c deleted");
    testfw::check(changes.at("nope") == std::optional<std::string>{}, "changes records deletion marker for nope");

    testfw::check_eq(tx.keys(store), std::vector<std::string>{"a"}, "keys after removals");
    testfw::check_eq(tx.size(store), std::size_t{1}, "size after removals");
}

// ---------------------------------------------------------------------------
// 2. KeyValueStore::apply
// ---------------------------------------------------------------------------
void test_apply() {
    KeyValueStore store;
    fill(store, {{"a", "1"}, {"b", "2"}, {"c", "3"}});

    Transaction empty;
    store.apply(empty);
    testfw::check_eq(store.size(), std::size_t{3}, "empty apply is a no-op");
    testfw::check_eq(store.get("a"), std::optional<std::string>{"1"}, "empty apply keeps values");

    Transaction tx;
    tx.set("a", "100");
    tx.set("new", "x");
    tx.remove("b", store);
    store.apply(tx);

    testfw::check_eq(store.get("a"), std::optional<std::string>{"100"}, "apply overwrites");
    testfw::check_eq(store.get("b"), std::optional<std::string>{}, "apply deletes");
    testfw::check_eq(store.get("c"), std::optional<std::string>{"3"}, "apply keeps untouched");
    testfw::check_eq(store.get("new"), std::optional<std::string>{"x"}, "apply adds");
    testfw::check_eq(store.size(), std::size_t{3}, "apply final size");
    testfw::check_eq(store.keys(), std::vector<std::string>{"a", "c", "new"}, "apply final keys sorted");

    // Deletion marker removes a key that appeared after the transaction started.
    KeyValueStore store2;
    Transaction tx2;
    testfw::check_eq(tx2.remove("later", store2), false, "remove absent key returns false");
    store2.set("later", "v");
    store2.apply(tx2);
    testfw::check_eq(store2.get("later"), std::optional<std::string>{}, "deletion marker applies to late key");
    testfw::check_eq(store2.size(), std::size_t{0}, "store empty after late delete");
}

// ---------------------------------------------------------------------------
// 3. Isolation: two transactions on one store.
// ---------------------------------------------------------------------------
void test_isolation_transactions() {
    KeyValueStore store;
    store.set("shared", "0");

    Transaction tx1;
    tx1.set("a", "1");
    tx1.set("shared", "1");

    testfw::check_eq(store.get("a"), std::optional<std::string>{}, "store isolated from tx1 (a)");
    testfw::check_eq(store.get("shared"), std::optional<std::string>{"0"}, "store isolated from tx1 (shared)");

    Transaction tx2;
    testfw::check_eq(tx2.get("a", store), std::optional<std::string>{}, "tx2 isolated from tx1 (a)");
    testfw::check_eq(tx2.get("shared", store), std::optional<std::string>{"0"}, "tx2 isolated from tx1 (shared)");
    testfw::check_eq(tx2.contains("a", store), false, "tx2 contains isolated");
    testfw::check_eq(tx2.keys(store), std::vector<std::string>{"shared"}, "tx2 keys isolated");
    testfw::check_eq(tx2.size(store), std::size_t{1}, "tx2 size isolated");

    tx2.set("b", "2");

    store.apply(tx1);
    testfw::check_eq(store.get("a"), std::optional<std::string>{"1"}, "tx1 a applied");
    testfw::check_eq(store.get("shared"), std::optional<std::string>{"1"}, "tx1 shared applied");

    testfw::check_eq(tx2.get("a", store), std::optional<std::string>{"1"}, "tx2 sees applied tx1 (a)");
    testfw::check_eq(tx2.get("b", store), std::optional<std::string>{"2"}, "tx2 sees own buffer (b)");
    testfw::check_eq(tx2.keys(store), std::vector<std::string>{"a", "b", "shared"}, "tx2 keys after tx1 apply");

    store.apply(tx2);
    testfw::check_eq(store.size(), std::size_t{3}, "final size after both applied");
    testfw::check_eq(store.get("b"), std::optional<std::string>{"2"}, "tx2 b applied");
}

// ---------------------------------------------------------------------------
// 4. Two Application sessions sharing one store (deterministic sequential).
// ---------------------------------------------------------------------------
void test_application_shared_store() {
    KeyValueStore store;
    Application a(store);
    Application b(store);

    run_app(a, "SET a 1\n");
    testfw::check_eq(store.get("a"), std::optional<std::string>{"1"}, "A direct set visible in store");
    testfw::check_eq(run_app_body(b, "GET a\n"), std::string("1\n"), "B sees A committed value");

    run_app(a, "BEGIN\nSET b 2\nDEL a\nCOMMIT\n");
    testfw::check_eq(store.get("b"), std::optional<std::string>{"2"}, "A committed b visible");
    testfw::check_eq(store.get("a"), std::optional<std::string>{}, "A committed DEL a visible");
    testfw::check_eq(run_app_body(b, "GET b\nGET a\n"), std::string("2\n(nil)\n"),
                     "B sees committed b and deleted a");

    run_app(a, "BEGIN\nSET c 99\nDEL b\nQUIT\n");
    testfw::check_eq(store.get("c"), std::optional<std::string>{}, "A QUIT discards buffered c");
    testfw::check_eq(store.get("b"), std::optional<std::string>{"2"}, "A QUIT keeps b");
    testfw::check_eq(run_app_body(b, "GET c\nGET b\n"), std::string("(nil)\n2\n"),
                     "B never sees A discarded buffer");
}

// ---------------------------------------------------------------------------
// 5. Isolation across threads: thread A holds a transaction open, thread B
//    must not observe any uncommitted value.
// ---------------------------------------------------------------------------
void test_isolation_threads() {
    KeyValueStore store;
    store.set("base", "0");

    std::atomic<bool> tx_open{false};
    std::atomic<bool> reader_done{false};
    std::atomic<int> violations{0};

    Transaction tx;
    Transaction reader_tx;

    std::thread writer([&] {
        tx.set("secret", "leaked");
        tx.remove("base", store);
        tx_open.store(true, std::memory_order_release);
        while (!reader_done.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        store.apply(tx);
    });

    std::thread reader([&] {
        while (!tx_open.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        for (int i = 0; i < 2000; ++i) {
            if (store.get("secret") != std::optional<std::string>{}) {
                ++violations;
            }
            if (store.get("base") != std::optional<std::string>{"0"}) {
                ++violations;
            }
            if (reader_tx.get("secret", store) != std::optional<std::string>{}) {
                ++violations;
            }
            if (reader_tx.get("base", store) != std::optional<std::string>{"0"}) {
                ++violations;
            }
        }
        reader_done.store(true, std::memory_order_release);
    });

    writer.join();
    reader.join();

    testfw::check_eq(violations.load(), 0, "no uncommitted value leaked to other readers");
    testfw::check_eq(store.get("secret"), std::optional<std::string>{"leaked"}, "secret committed after apply");
    testfw::check_eq(store.get("base"), std::optional<std::string>{}, "base deleted after apply");
}

// ---------------------------------------------------------------------------
// 6. Conflict: last COMMIT wins.
// ---------------------------------------------------------------------------
void test_conflict_last_commit_wins() {
    KeyValueStore store;
    store.set("k", "initial");

    Transaction t1;
    t1.set("k", "t1");
    Transaction t2;
    t2.set("k", "t2");

    store.apply(t1);
    testfw::check_eq(store.get("k"), std::optional<std::string>{"t1"}, "first commit visible");
    store.apply(t2);
    testfw::check_eq(store.get("k"), std::optional<std::string>{"t2"}, "last commit wins");

    KeyValueStore store2;
    store2.set("k", "initial");
    Transaction t3;
    t3.set("k", "t3");
    Transaction t4;
    t4.set("k", "t4");
    store2.apply(t4);
    store2.apply(t3);
    testfw::check_eq(store2.get("k"), std::optional<std::string>{"t3"}, "last commit wins regardless of start order");
}

// ---------------------------------------------------------------------------
// 7. Application-level errors and edge cases (exact output).
// ---------------------------------------------------------------------------
void test_application_errors() {
    Application app;

    testfw::check_eq(run_app_body(app, "COMMIT\nROLLBACK\n"),
                     std::string("ERR no transaction\nERR no transaction\n"),
                     "COMMIT/ROLLBACK without BEGIN");

    testfw::check_eq(run_app_body(app, "BEGIN\nBEGIN\nROLLBACK\n"),
                     std::string("OK\nERR transaction already started\nOK\n"),
                     "double BEGIN rejected");

    testfw::check_eq(run_app_body(app, "BEGIN\nCLEAR\nROLLBACK\n"),
                     std::string("OK\nERR CLEAR is not allowed inside a transaction\nOK\n"),
                     "CLEAR inside transaction rejected");

    testfw::check_eq(run_app_body(app, "BEGIN x\nCOMMIT x\nROLLBACK x\n"),
                     std::string("ERR usage: BEGIN\nERR usage: COMMIT\nERR usage: ROLLBACK\n"),
                     "extra arguments rejected");

    testfw::check_eq(run_app_body(app, "BEGIN\nSET k v\nEXIT\n"),
                     std::string("OK\nOK\nBye.\n"),
                     "EXIT inside transaction exits normally");

    // QUIT inside a transaction discards the buffer.
    KeyValueStore store_quit;
    Application app_quit(store_quit);
    testfw::check_eq(run_app_body(app_quit, "BEGIN\nSET k v\nQUIT\n"),
                     std::string("OK\nOK\nBye.\n"),
                     "QUIT inside transaction output");
    testfw::check_eq(store_quit.get("k"), std::optional<std::string>{}, "QUIT discards buffered set");
    testfw::check_eq(store_quit.size(), std::size_t{0}, "store unchanged after QUIT-in-transaction");

    // End of input inside a transaction also discards the buffer.
    KeyValueStore store_eof;
    Application app_eof(store_eof);
    run_app(app_eof, "BEGIN\nSET k v\n");
    testfw::check_eq(store_eof.get("k"), std::optional<std::string>{}, "EOF discards buffered set");

    std::string help = run_app_body(app, "HELP\n");
    testfw::check(help.find("BEGIN") != std::string::npos &&
                      help.find("COMMIT") != std::string::npos &&
                      help.find("ROLLBACK") != std::string::npos,
                  "HELP lists transaction commands");
}

} // namespace

int main() {
    testfw::test("transaction buffer", test_transaction_buffer);
    testfw::test("apply", test_apply);
    testfw::test("isolation: two transactions", test_isolation_transactions);
    testfw::test("application shared store", test_application_shared_store);
    testfw::test("isolation: threads", test_isolation_threads);
    testfw::test("conflict: last commit wins", test_conflict_last_commit_wins);
    testfw::test("application errors", test_application_errors);
    return testfw::report();
}
