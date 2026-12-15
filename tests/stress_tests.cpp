#include "kv/application.h"
#include "kv/key_value_store.h"
#include "kv/transaction.h"

#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using kv::Application;
using kv::KeyValueStore;
using kv::Transaction;

using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Discard all output without allocating huge buffers.
class NullBuffer : public std::streambuf {
protected:
    int overflow(int c) override {
        return c == EOF ? EOF : 0;
    }
};

// Deterministic command stream covering all commands plus error paths.
void generate_commands(std::ostream& out, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        const int op = static_cast<int>(i % 14);
        const std::string key = "k" + std::to_string(i % 64);
        const std::string value = "v" + std::to_string(i);
        switch (op) {
            case 0: out << "SET " << key << " " << value << '\n'; break;
            case 1: out << "GET " << key << '\n'; break;
            case 2: out << "DEL " << key << '\n'; break;
            case 3: out << "EXISTS " << key << '\n'; break;
            case 4: out << "KEYS\n"; break;
            case 5: out << "SIZE\n"; break;
            case 6: out << "BEGIN\n"; break;
            case 7: out << "COMMIT\n"; break;
            case 8: out << "ROLLBACK\n"; break;
            case 9: out << "NO_SUCH_COMMAND\n"; break;
            case 10: out << '\n'; break;
            case 11: out << "SET\n"; break;
            case 12: out << "CLEAR\n"; break;
            default: out << "SET bad key " << value << " extra\n"; break;
        }
    }
    out << "QUIT\n";
}

// Run a subprocess, feed it `input_path` on stdin, discard stdout/stderr.
// Returns the exit code, -1 on signal/exec failure, -2 on timeout.
int run_subprocess(const std::string& executable, const std::string& input_path, int timeout_seconds) {
    const pid_t pid = fork();
    if (pid < 0) {
        std::cout << "  fork failed\n";
        return -1;
    }
    if (pid == 0) {
        const int in_fd = open(input_path.c_str(), O_RDONLY);
        if (in_fd < 0) {
            _exit(127);
        }
        if (dup2(in_fd, STDIN_FILENO) < 0) {
            _exit(127);
        }
        close(in_fd);
        const int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            dup2(null_fd, STDOUT_FILENO);
            dup2(null_fd, STDERR_FILENO);
            close(null_fd);
        }
        char* argv[] = {const_cast<char*>(executable.c_str()), nullptr};
        execv(executable.c_str(), argv);
        _exit(127);
    }

    const Clock::time_point start = Clock::now();
    int status = 0;
    for (;;) {
        const pid_t result = waitpid(pid, &status, WNOHANG);
        if (result == pid) {
            if (WIFEXITED(status)) {
                return WEXITSTATUS(status);
            }
            return -1;
        }
        if (result < 0) {
            return -1;
        }
        if (ms_since(start) > static_cast<double>(timeout_seconds) * 1000.0) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            return -2;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

// ---------------------------------------------------------------------------
// A. In-process: a large command stream through Application.
// ---------------------------------------------------------------------------
bool scenario_inprocess(std::size_t count) {
    NullBuffer null_buffer;
    std::ostream null(&null_buffer);
    std::ostringstream input;
    generate_commands(input, count);

    std::istringstream in(input.str());
    Application app;

    const Clock::time_point start = Clock::now();
    const int rc = app.run(in, null);
    const double ms = ms_since(start);

    std::cout << "in-process stress: " << count << " commands -> rc=" << rc
              << " in " << ms << " ms\n";
    if (rc != 0) {
        std::cout << "  [FAIL] Application::run returned " << rc << '\n';
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// B. CLI: a large command stream through the real binary (subprocess).
// ---------------------------------------------------------------------------
bool scenario_cli(const std::string& executable, const std::string& out_dir, std::size_t count) {
    if (executable.empty()) {
        std::cout << "  [FAIL] CLI stress requires the target_exec path\n";
        return false;
    }
    const std::string path = out_dir + "/cli_stress.input";
    {
        std::ofstream file(path);
        if (!file) {
            std::cout << "  [FAIL] cannot write input file " << path << '\n';
            return false;
        }
        generate_commands(file, count);
    }

    const Clock::time_point start = Clock::now();
    const int rc = run_subprocess(executable, path, 120);
    const double ms = ms_since(start);

    std::cout << "CLI stress: " << count << " commands -> exit=" << rc
              << " in " << ms << " ms\n";
    if (rc != 0) {
        std::cout << "  [FAIL] target_exec exited with " << rc << '\n';
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// C. Differential test: random operations against a reference model.
// ---------------------------------------------------------------------------
std::vector<std::string> visible_keys(const std::map<std::string, std::string>& model,
                                      const std::map<std::string, std::optional<std::string>>& buffer) {
    std::set<std::string> keys;
    for (const auto& entry : model) {
        keys.insert(entry.first);
    }
    for (const auto& entry : buffer) {
        if (entry.second) {
            keys.insert(entry.first);
        } else {
            keys.erase(entry.first);
        }
    }
    return std::vector<std::string>(keys.begin(), keys.end());
}

std::vector<std::string> committed_keys(const std::map<std::string, std::string>& model) {
    std::vector<std::string> keys;
    keys.reserve(model.size());
    for (const auto& entry : model) {
        keys.push_back(entry.first);
    }
    return keys;
}

bool scenario_differential(std::size_t operations) {
    KeyValueStore store;
    std::map<std::string, std::string> model;
    std::map<std::string, std::optional<std::string>> buffer;
    bool in_transaction = false;
    Transaction tx;

    std::mt19937 gen(20261215u);
    std::uniform_int_distribution<int> key_dist(0, 49);
    std::uniform_int_distribution<int> value_dist(0, 999);
    std::uniform_int_distribution<int> op_dist(0, 99);

    // The store only ever reflects committed data; the transaction additionally
    // reflects the pending buffer.
    auto committed_get = [&](const std::string& key) -> std::optional<std::string> {
        const auto it = model.find(key);
        return it == model.end() ? std::optional<std::string>{} : std::optional<std::string>{it->second};
    };
    auto visible_get = [&](const std::string& key) -> std::optional<std::string> {
        const auto it = buffer.find(key);
        if (it != buffer.end()) {
            return it->second;
        }
        return committed_get(key);
    };

    const Clock::time_point start = Clock::now();

    for (std::size_t i = 0; i < operations; ++i) {
        const int op = op_dist(gen);
        const std::string key = "k" + std::to_string(key_dist(gen));
        const std::string value = "v" + std::to_string(value_dist(gen));

        if (!in_transaction && op < 15) {
            tx = Transaction();
            buffer.clear();
            in_transaction = true;
        } else if (in_transaction && op < 30) {
            if (op < 22) {
                for (const auto& entry : buffer) {
                    if (entry.second) {
                        model[entry.first] = *entry.second;
                    } else {
                        model.erase(entry.first);
                    }
                }
                store.apply(tx);
            }
            buffer.clear();
            in_transaction = false;
        } else if (op < 75) {
            if (in_transaction) {
                tx.set(key, value);
                buffer[key] = value;
            } else {
                store.set(key, value);
                model[key] = value;
            }
        } else if (op < 92) {
            bool existed;
            if (in_transaction) {
                const auto it = buffer.find(key);
                existed = (it != buffer.end()) ? it->second.has_value() : (model.count(key) != 0);
                const bool result = tx.remove(key, store);
                if (result != existed) {
                    std::cout << "  [FAIL] DEL return mismatch at op " << i << ": expected "
                              << existed << ", got " << result << '\n';
                    return false;
                }
                buffer[key] = std::nullopt;
            } else {
                existed = (model.count(key) != 0);
                const bool result = store.remove(key);
                if (result != existed) {
                    std::cout << "  [FAIL] DEL return mismatch at op " << i << ": expected "
                              << existed << ", got " << result << '\n';
                    return false;
                }
                model.erase(key);
            }
        } else {
            // Read path: verify the committed view and, inside a transaction, the
            // read-your-writes view.
            if (store.get(key) != committed_get(key)) {
                std::cout << "  [FAIL] committed GET mismatch at op " << i << " for " << key << '\n';
                return false;
            }
            if (store.contains(key) != (model.count(key) != 0)) {
                std::cout << "  [FAIL] committed EXISTS mismatch at op " << i << " for " << key << '\n';
                return false;
            }
            if (in_transaction) {
                if (tx.get(key, store) != visible_get(key)) {
                    std::cout << "  [FAIL] transaction GET mismatch at op " << i << " for " << key << '\n';
                    return false;
                }
                const bool expected_contains = visible_get(key).has_value();
                if (tx.contains(key, store) != expected_contains) {
                    std::cout << "  [FAIL] transaction EXISTS mismatch at op " << i << " for " << key << '\n';
                    return false;
                }
            }
        }

        if (i % 50 == 0) {
            const std::vector<std::string> expected_committed = committed_keys(model);
            if (store.keys() != expected_committed) {
                std::cout << "  [FAIL] committed KEYS mismatch at op " << i << '\n';
                return false;
            }
            if (store.size() != model.size()) {
                std::cout << "  [FAIL] committed SIZE mismatch at op " << i << '\n';
                return false;
            }
            if (in_transaction) {
                if (tx.keys(store) != visible_keys(model, buffer)) {
                    std::cout << "  [FAIL] transaction KEYS mismatch at op " << i << '\n';
                    return false;
                }
                if (tx.size(store) != visible_keys(model, buffer).size()) {
                    std::cout << "  [FAIL] transaction SIZE mismatch at op " << i << '\n';
                    return false;
                }
            }
        }
        if (i % 200 == 0) {
            for (const auto& entry : model) {
                if (store.get(entry.first) != std::optional<std::string>{entry.second}) {
                    std::cout << "  [FAIL] committed value mismatch at op " << i << " for " << entry.first << '\n';
                    return false;
                }
            }
        }
    }

    const double ms = ms_since(start);
    std::cout << "differential stress: " << operations << " operations -> consistent in " << ms << " ms\n";
    return true;
}

// ---------------------------------------------------------------------------
// D. Multithreaded stress: N writers commit versioned transactions on a shared
//    store while a reader verifies it never observes a torn (partially applied)
//    transaction. Each writer owns a disjoint group of keys, so versions within
//    a group are strictly increasing; an atomic apply guarantees the reader's
//    observed version sequence is non-decreasing within each group.
// ---------------------------------------------------------------------------
bool scenario_multithreaded(int writers_count, int iterations) {
    const int keys_per_group = 10;
    KeyValueStore store;

    // Seed each group so keys are always present for the reader.
    for (int g = 0; g < writers_count; ++g) {
        for (int k = 0; k < keys_per_group; ++k) {
            store.set("g" + std::to_string(g) + "_k" + std::to_string(k),
                      "g" + std::to_string(g) + ":0");
        }
    }

    std::atomic<bool> stop{false};
    std::atomic<int> violations{0};

    std::thread reader([&] {
        while (!stop.load(std::memory_order_acquire)) {
            for (int g = 0; g < writers_count; ++g) {
                int previous = -1;
                const std::string prefix = "g" + std::to_string(g) + ":";
                for (int k = 0; k < keys_per_group; ++k) {
                    const std::string key = "g" + std::to_string(g) + "_k" + std::to_string(k);
                    const auto value = store.get(key);
                    if (!value || value->compare(0, prefix.size(), prefix) != 0) {
                        ++violations;
                        continue;
                    }
                    const int version = std::stoi(value->substr(prefix.size()));
                    if (version < previous) {
                        ++violations;
                    }
                    previous = version;
                }
            }
            std::this_thread::yield();
        }
    });

    const Clock::time_point start = Clock::now();

    std::vector<std::thread> writers;
    writers.reserve(static_cast<std::size_t>(writers_count));
    for (int g = 0; g < writers_count; ++g) {
        writers.emplace_back([&, g] {
            for (int v = 1; v <= iterations; ++v) {
                Transaction tx;
                for (int k = 0; k < keys_per_group; ++k) {
                    tx.set("g" + std::to_string(g) + "_k" + std::to_string(k),
                           "g" + std::to_string(g) + ":" + std::to_string(v));
                }
                store.apply(tx);
            }
        });
    }
    for (auto& w : writers) {
        w.join();
    }
    stop.store(true, std::memory_order_release);
    reader.join();

    const double ms = ms_since(start);

    // Final integrity: every group must hold the last committed version uniformly.
    for (int g = 0; g < writers_count; ++g) {
        const std::string expected = "g" + std::to_string(g) + ":" + std::to_string(iterations);
        for (int k = 0; k < keys_per_group; ++k) {
            const std::string key = "g" + std::to_string(g) + "_k" + std::to_string(k);
            if (store.get(key) != std::optional<std::string>{expected}) {
                ++violations;
            }
        }
    }

    std::cout << "multithreaded stress: " << writers_count << " threads x " << iterations
              << " transactions -> " << ms << " ms, violations=" << violations.load() << '\n';
    if (violations.load() != 0) {
        std::cout << "  [FAIL] reader observed a torn transaction or corrupt data\n";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// E. Many transactions in a row: rollback must not leak state, commit must
//    leave a consistent store.
// ---------------------------------------------------------------------------
bool scenario_many_transactions(std::size_t cycles) {
    KeyValueStore store;
    store.set("k0", "base0");
    store.set("k1", "base1");

    const Clock::time_point start = Clock::now();

    for (std::size_t i = 0; i < cycles; ++i) {
        Transaction tx;
        tx.set("k0", "tmp" + std::to_string(i));
        tx.set("extra" + std::to_string(i % 10), "x");
        tx.remove("k1", store);
        // Rollback: simply discard the transaction (no apply).
        if (store.get("k0") != std::optional<std::string>{"base0"} ||
            store.get("k1") != std::optional<std::string>{"base1"} ||
            store.size() != 2) {
            std::cout << "  [FAIL] rollback leaked state at cycle " << i << '\n';
            return false;
        }
    }

    for (std::size_t i = 0; i < cycles; ++i) {
        Transaction tx;
        tx.set("k0", "commit" + std::to_string(i));
        store.apply(tx);
    }

    const double ms = ms_since(start);

    if (store.get("k0") != std::optional<std::string>{"commit" + std::to_string(cycles - 1)} ||
        store.size() != 2) {
        std::cout << "  [FAIL] final state after commit cycles is inconsistent\n";
        return false;
    }

    std::cout << "many transactions: " << cycles << " rollback + " << cycles
              << " commit cycles -> " << ms << " ms\n";
    return true;
}

} // namespace

int main(int argc, char** argv) {
    const std::string executable = argc > 1 ? argv[1] : "";
    const std::string out_dir = argc > 2 ? argv[2] : ".";

    bool ok = true;
    ok = scenario_inprocess(200000) && ok;
    ok = scenario_cli(executable, out_dir, 200000) && ok;
    ok = scenario_differential(100000) && ok;
    ok = scenario_multithreaded(8, 2000) && ok;
    ok = scenario_many_transactions(5000) && ok;

    std::cout << '\n' << (ok ? "STRESS OK" : "STRESS FAILED") << '\n';
    return ok ? 0 : 1;
}
