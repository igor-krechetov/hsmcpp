// Copyright (C) 2026 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
//
// Repeatable heap-usage benchmark for hsmcpp (STD dispatcher).
//
// Method: AllocTracker.cpp replaces global operator new/delete and counts REQUESTED bytes, so the result
// is independent of malloc internals and covers every thread (including the dispatcher thread).
// Every scenario is built at several sizes; per-element cost is derived from the two largest sizes
// (exact slope, so fixed cost cancels out). Each scenario ends with a leak check (live bytes must return
// to the starting value).
//
// Usage:
//   memory_benchmark                       print results
//   memory_benchmark --update <file>       (re)write baseline file
//   memory_benchmark --check <file>        compare with baseline, exit 1 on regression
//   options: --tolerance <percent> (default 2), --slack <bytes> (default 32)
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "AllocTracker.hpp"
#include <hsmcpp/HsmEventDispatcherSTD.hpp>
#include <hsmcpp/hsm.hpp>

using namespace hsmcpp;
using alloctracker::Snapshot;

namespace {

constexpr int SYNC_TIMEOUT_MS = 5000;
constexpr EventID_t EV = 0;

using Metrics = std::map<std::string, long long>;
using SetupFn = std::function<void(HierarchicalStateMachine&, int)>;
// Extra values reported by exec(). Plain struct on purpose: inserting into a std::map inside exec()
// would allocate and pollute the measurement.
struct ExecExtra {
    bool valid = false;
    long long steadyGrowthBytes = 0;
    long long allocsPer1000 = 0;
};
using ExecFn = std::function<void(HierarchicalStateMachine&, int, ExecExtra&)>;

struct Scenario {
    std::string name;
    std::vector<int> sizes;  // at least 2 values; ascending
    SetupFn setup;
    ExecFn exec;
};

// Capture larger than std::function small-buffer so callbacks cost a heap block, as typical user lambdas do
struct HeavyCapture {
    long long a = 1, b = 2, c = 3, d = 4;
};

void transitionOrDie(HierarchicalStateMachine& hsm, const EventID_t event) {
    if (!hsm.transitionSync(event, SYNC_TIMEOUT_MS)) {
        std::fprintf(stderr, "transitionSync(%d) failed\n", static_cast<int>(event));
        std::exit(2);
    }
}

Metrics runOnce(const Scenario& sc, const int n) {
    alloctracker::settle();
    alloctracker::resetPeak();
    const Snapshot s0 = alloctracker::snapshot();

    auto dispatcher = HsmEventDispatcherSTD::create();
    const Snapshot s1 = alloctracker::snapshot();

    auto hsm = std::make_shared<HierarchicalStateMachine>(0);
    const Snapshot s2 = alloctracker::snapshot();

    sc.setup(*hsm, n);
    const Snapshot s3 = alloctracker::snapshot();

    if (!hsm->initialize(dispatcher)) {
        std::fprintf(stderr, "initialize() failed in %s/%d\n", sc.name.c_str(), n);
        std::exit(2);
    }
    alloctracker::settle();
    const Snapshot s4 = alloctracker::snapshot();

    ExecExtra extra;

    sc.exec(*hsm, n, extra);
    alloctracker::settle();
    const Snapshot s5 = alloctracker::snapshot();

    hsm.reset();
    dispatcher.reset();
    alloctracker::settle();
    const Snapshot s6 = alloctracker::snapshot();

    Metrics m;  // allocated after the last snapshot on purpose

    if (extra.valid) {
        m["steady_growth_bytes"] = extra.steadyGrowthBytes;
        m["allocs_per_1000_transitions"] = extra.allocsPer1000;
    }
    m["dispatcher_bytes"] = s1.liveBytes - s0.liveBytes;
    m["hsm_ctor_bytes"] = s2.liveBytes - s1.liveBytes;
    m["reg_bytes"] = s3.liveBytes - s2.liveBytes;
    m["reg_allocs"] = s3.allocs - s2.allocs;
    m["init_bytes"] = s4.liveBytes - s3.liveBytes;
    m["exec_bytes"] = s5.liveBytes - s4.liveBytes;
    m["total_bytes"] = s5.liveBytes - s0.liveBytes;
    m["peak_bytes"] = s5.peakBytes - s0.liveBytes;
    m["leak_bytes"] = s6.liveBytes - s0.liveBytes;
    return m;
}

// ----------------------------------------------------------------------------------------------
// scenario builders

void setupFlatRing(HierarchicalStateMachine& hsm, const int n) {
    for (int i = 0; i < n; ++i) {
        hsm.registerState(i);
    }
    for (int i = 0; i < n; ++i) {
        hsm.registerTransition(i, (i + 1) % n, EV);
    }
}

void setupFlatRingCallbacks(HierarchicalStateMachine& hsm, const int n) {
    const HeavyCapture hc;

    for (int i = 0; i < n; ++i) {
        hsm.registerState(
            i,
            [hc](const VariantVector_t&) { (void)hc.a; },
            [hc](const VariantVector_t&) { return hc.b > 0; },
            [hc]() { return hc.c > 0; });
    }
    for (int i = 0; i < n; ++i) {
        hsm.registerTransition(
            i, (i + 1) % n, EV, [hc](const VariantVector_t&) { (void)hc.d; }, [hc](const VariantVector_t&) { return hc.a > 0; });
    }
}

// state 0 is the root of a chain: 0 > 1 > 2 > ... > n-1 (each state is the entry point of the previous one)
void setupHierarchyChain(HierarchicalStateMachine& hsm, const int n) {
    for (int i = 0; i < n; ++i) {
        hsm.registerState(i);
    }
    for (int i = 0; i + 1 < n; ++i) {
        hsm.registerSubstateEntryPoint(i, i + 1);
    }
}

// state 0 --EV--> states 1..n at the same time (parallel regions)
void setupParallelFanout(HierarchicalStateMachine& hsm, const int n) {
    for (int i = 0; i <= n; ++i) {
        hsm.registerState(i);
    }
    for (int i = 1; i <= n; ++i) {
        hsm.registerTransition(0, i, EV);
    }
}

// n groups: P=4k (composite), A=4k+1 (entry), B=4k+2, H=4k+3 (history)
void setupHistoryGroups(HierarchicalStateMachine& hsm, const int n) {
    for (int k = 0; k < n; ++k) {
        hsm.registerState(4 * k);
        hsm.registerState(4 * k + 1);
        hsm.registerState(4 * k + 2);
        hsm.registerSubstateEntryPoint(4 * k, 4 * k + 1);
        hsm.registerSubstate(4 * k, 4 * k + 2);
        hsm.registerHistory(4 * k, 4 * k + 3);
        hsm.registerTransition(4 * k + 1, 4 * k + 2, EV);
    }
}

void execOne(HierarchicalStateMachine& hsm, int, ExecExtra&) {
    transitionOrDie(hsm, EV);
}

// Steady state: run many transitions, report growth and allocations per transition.
ExecFn makeSteadyExec(const bool withPayload) {
    return [withPayload](HierarchicalStateMachine& hsm, int, ExecExtra& ex) {
        constexpr int WARMUP = 50;
        constexpr int RUNS = 500;
        const std::string payload(64, 'x');
        auto fire = [&]() {
            if (withPayload) {
                if (!hsm.transitionSync(EV, SYNC_TIMEOUT_MS, payload, 42)) {
                    std::exit(2);
                }
            } else {
                transitionOrDie(hsm, EV);
            }
        };

        for (int i = 0; i < WARMUP; ++i) {
            fire();
        }
        alloctracker::settle();
        const Snapshot a = alloctracker::snapshot();

        for (int i = 0; i < RUNS; ++i) {
            fire();
        }
        alloctracker::settle();
        const Snapshot b = alloctracker::snapshot();

        ex.valid = true;
        ex.steadyGrowthBytes = b.liveBytes - a.liveBytes;
        ex.allocsPer1000 = (b.allocs - a.allocs) * 1000 / RUNS;
    };
}

std::vector<Scenario> buildScenarios() {
    return {
        {"flat_ring", {10, 100, 1000}, setupFlatRing, execOne},
        {"flat_ring_callbacks", {10, 100, 1000}, setupFlatRingCallbacks, execOne},
        {"hierarchy_chain", {20, 50, 100}, setupHierarchyChain, [](HierarchicalStateMachine&, int, ExecExtra&) {}},
        {"parallel_fanout", {10, 50, 100}, setupParallelFanout, execOne},
        {"history_groups", {10, 50, 100}, setupHistoryGroups, execOne},
        {"runtime_steady", {10, 100}, setupFlatRing, makeSteadyExec(false)},
        {"runtime_payload", {10, 100}, setupFlatRing, makeSteadyExec(true)},
    };
}

// ----------------------------------------------------------------------------------------------

std::map<std::string, long long> loadBaseline(const std::string& path) {
    std::map<std::string, long long> res;
    std::ifstream f(path);
    std::string line;

    while (std::getline(f, line)) {
        if (!line.empty() && '#' != line[0]) {
            std::istringstream is(line);
            std::string key;
            long long val;

            if (is >> key >> val) {
                res[key] = val;
            }
        }
    }
    return res;
}

// Peak depends on how many events the dispatcher thread has queued at that instant (timing), so it gets
// extra headroom: a few queued-event nodes. All other metrics are deterministic.
long long slackFor(const std::string& key, const long long defaultSlack) {
    const std::string suffix = ".peak_bytes";
    const bool isPeak = key.size() > suffix.size() && 0 == key.compare(key.size() - suffix.size(), suffix.size(), suffix);

    return isPeak ? std::max<long long>(defaultSlack, 512) : defaultSlack;
}

// ----------------------------------------------------------------------------------------------
// Per-operation cost (informational, not gated). Each operation is repeated and averaged.

struct OpCost {
    long long allocs = 0;     // allocations per operation
    long long bytes = 0;      // requested bytes per operation (sum of all allocations, incl. temporary ones)
    long long net = 0;        // live bytes change per operation (retained)
    long long peak = 0;       // max live bytes above the starting level
};

OpCost measureOp(const std::function<void()>& op, const int reps = 20) {
    OpCost c;
    long long allocs = 0, bytes = 0, net = 0;

    for (int i = 0; i < reps; ++i) {
        alloctracker::settle();
        alloctracker::resetPeak();
        const Snapshot a = alloctracker::snapshot();

        op();
        alloctracker::settle();
        const Snapshot b = alloctracker::snapshot();

        allocs += b.allocs - a.allocs;
        bytes += b.totalBytes - a.totalBytes;
        net += b.liveBytes - a.liveBytes;
        c.peak = std::max(c.peak, b.peakBytes - a.liveBytes);
    }
    c.allocs = allocs / reps;
    c.bytes = bytes / reps;
    c.net = net / reps;
    return c;
}

void printOp(const char* name, const OpCost& c) {
    std::printf("  %-52s allocs=%-4lld requested=%-6lld B  retained=%-4lld B  peak=%-6lld B\n", name, c.allocs, c.bytes, c.net, c.peak);
}

void printOperationCosts() {
    enum : StateID_t { A = 0, B, P, C1, C2, X, Q, R };
    enum : EventID_t { E_AB = 0, E_BA, E_A_P, E_P_A, E_P_X, E_A_Q, E_Q_A, E_P_R };

    std::printf("\n== operation cost (steady state, average of 20 runs; STD dispatcher thread included) ==\n");

    auto dispatcher = HsmEventDispatcherSTD::create();
    auto hsm = std::make_shared<HierarchicalStateMachine>(A);

    hsm->registerState(A);
    hsm->registerState(B);
    hsm->registerState(P);
    hsm->registerState(C1);
    hsm->registerState(C2);
    // X always rejects entry -> any transition into it is cancelled
    hsm->registerState(X, nullptr, [](const VariantVector_t&) { return false; });
    hsm->registerState(Q);
    hsm->registerState(R, nullptr, [](const VariantVector_t&) { return false; });
    hsm->registerSubstateEntryPoint(P, C1);
    hsm->registerSubstate(P, C2);
    hsm->registerSubstateEntryPoint(Q, R);

    hsm->registerTransition(A, B, E_AB);
    hsm->registerTransition(B, A, E_BA);
    hsm->registerTransition(A, P, E_A_P);
    hsm->registerTransition(P, A, E_P_A);
    hsm->registerTransition(P, X, E_P_X);
    hsm->registerTransition(A, Q, E_A_Q);
    hsm->registerTransition(P, R, E_P_R);

    if (!hsm->initialize(dispatcher)) {
        std::exit(2);
    }
    alloctracker::settle();

    // warm-up so one-time allocations do not skew the first measurement
    for (int i = 0; i < 5; ++i) {
        transitionOrDie(*hsm, E_AB);
        transitionOrDie(*hsm, E_BA);
        transitionOrDie(*hsm, E_A_P);
        transitionOrDie(*hsm, E_P_A);
    }

    // measured operations come in pairs; the reverse half is only there to restore the starting state (measured too)
    OpCost simple, back, into, outOf;
    auto pairMeasure = [&](const EventID_t fwd, const EventID_t rev, OpCost& cf, OpCost& cr) {
        constexpr int REPS = 20;
        OpCost f, r;
        long long fa = 0, fb = 0, fn = 0, ra = 0, rb = 0, rn = 0;

        for (int i = 0; i < REPS; ++i) {
            alloctracker::settle();
            alloctracker::resetPeak();
            const Snapshot a = alloctracker::snapshot();

            transitionOrDie(*hsm, fwd);
            alloctracker::settle();
            const Snapshot b = alloctracker::snapshot();

            alloctracker::resetPeak();
            transitionOrDie(*hsm, rev);
            alloctracker::settle();
            const Snapshot c = alloctracker::snapshot();

            fa += b.allocs - a.allocs;
            fb += b.totalBytes - a.totalBytes;
            fn += b.liveBytes - a.liveBytes;
            f.peak = std::max(f.peak, b.peakBytes - a.liveBytes);
            ra += c.allocs - b.allocs;
            rb += c.totalBytes - b.totalBytes;
            rn += c.liveBytes - b.liveBytes;
            r.peak = std::max(r.peak, c.peakBytes - b.liveBytes);
        }
        cf = {fa / REPS, fb / REPS, fn / REPS, f.peak};
        cr = {ra / REPS, rb / REPS, rn / REPS, r.peak};
    };

    pairMeasure(E_AB, E_BA, simple, back);
    printOp("simple transition        A -> B", simple);
    printOp("simple transition        B -> A", back);

    pairMeasure(E_A_P, E_P_A, into, outOf);
    printOp("into composite           A -> P (enters substate C1)", into);
    printOp("out of composite         P/C1 -> A", outOf);

    // cancelled transitions: state must stay unchanged, so the same call can be repeated
    transitionOrDie(*hsm, E_A_P);
    OpCost cancelFrom = measureOp([&]() { (void)hsm->transitionSync(E_P_X, SYNC_TIMEOUT_MS); });
    printOp("cancelled, from composite  P/C1 -> X (X rejects entry)", cancelFrom);
    OpCost cancelInto = measureOp([&]() { (void)hsm->transitionSync(E_P_R, SYNC_TIMEOUT_MS); });
    printOp("cancelled, from composite  P/C1 -> R (R rejects entry)", cancelInto);
    std::printf("  (after cancellations C1 still active: %s)\n", hsm->isStateActive(C1) ? "yes" : "NO");
    transitionOrDie(*hsm, E_P_A);

    OpCost cancelIntoComposite;
    // Q is a composite whose only entry point (R) rejects entry: transition A -> Q is cancelled
    cancelIntoComposite = measureOp([&]() { (void)hsm->transitionSync(E_A_Q, SYNC_TIMEOUT_MS); });
    printOp("cancelled, into composite  A -> Q (entry child rejects)", cancelIntoComposite);

    hsm.reset();
    dispatcher.reset();
}

void printSizeTable() {
    std::printf("\n== HSM size table (flat machine, N states, 2N transitions: ring forward + backward) ==\n");

    for (const bool callbacks : {false, true}) {
        std::printf("\n-- %s --\n", callbacks ? "with 3 state callbacks + 1 transition callback per state (32 B captures)" : "no callbacks");
        std::printf("  %6s %6s | %9s %8s %9s | %9s %9s | %10s\n", "states", "trans", "reg_bytes", "allocs", "init_B", "total_B", "peak_B", "B/state");

        for (const int n : {3, 10, 50, 100}) {
            Scenario sc{"size", {n, n}, nullptr, execOne};

            sc.setup = [callbacks](HierarchicalStateMachine& h, int cnt) {
                const HeavyCapture hc;

                for (int i = 0; i < cnt; ++i) {
                    if (callbacks) {
                        h.registerState(
                            i,
                            [hc](const VariantVector_t&) { (void)hc.a; },
                            [hc](const VariantVector_t&) { return hc.b > 0; },
                            [hc]() { return hc.c > 0; });
                    } else {
                        h.registerState(i);
                    }
                }
                for (int i = 0; i < cnt; ++i) {
                    const StateID_t next = (i + 1) % cnt;

                    if (callbacks) {
                        h.registerTransition(i, next, 0, [hc](const VariantVector_t&) { (void)hc.d; });
                        h.registerTransition(next, i, 1, [hc](const VariantVector_t&) { (void)hc.d; });
                    } else {
                        h.registerTransition(i, next, 0);
                        h.registerTransition(next, i, 1);
                    }
                }
            };

            const Metrics m = runOnce(sc, n);

            std::printf("  %6d %6d | %9lld %8lld %9lld | %9lld %9lld | %10lld\n",
                        n, 2 * n, m.at("reg_bytes"), m.at("reg_allocs"), m.at("init_bytes"), m.at("total_bytes"), m.at("peak_bytes"), m.at("total_bytes") / n);
        }
    }
    std::printf("\n  fixed cost: dispatcher 728 B + empty HSM 1104 B (see per-scenario output above); total_B includes them (hence the high B/state for tiny machines).\n");
}

}  // namespace

int main(const int argc, const char** argv) {
    std::string checkFile;
    std::string updateFile;
    double tolerancePct = 2.0;
    long long slack = 32;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];

        if ("--check" == a && i + 1 < argc) {
            checkFile = argv[++i];
        } else if ("--update" == a && i + 1 < argc) {
            updateFile = argv[++i];
        } else if ("--tolerance" == a && i + 1 < argc) {
            tolerancePct = std::atof(argv[++i]);
        } else if ("--slack" == a && i + 1 < argc) {
            slack = std::atoll(argv[++i]);
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", a.c_str());
            return 2;
        }
    }

    if (sizeof(void*) != 8) {
        std::printf("[SKIP] baseline is defined for 64-bit targets only\n");
        return 0;
    }

    // warm-up: first use of dispatcher/HSM may allocate process-wide one-time state
    {
        Scenario warm{"warmup", {10, 10}, setupFlatRing, execOne};
        (void)runOnce(warm, 10);
    }

    std::map<std::string, long long> results;
    bool leak = false;

    std::printf("hsmcpp heap usage (requested bytes, STD dispatcher)\n");
    for (const Scenario& sc : buildScenarios()) {
        std::printf("\n== %s ==\n", sc.name.c_str());

        std::vector<Metrics> perSize;

        for (const int n : sc.sizes) {
            perSize.push_back(runOnce(sc, n));
        }

        for (std::size_t i = 0; i < sc.sizes.size(); ++i) {
            std::printf("  n=%-5d", sc.sizes[i]);
            for (const auto& kv : perSize[i]) {
                std::printf(" %s=%lld", kv.first.c_str(), kv.second);
                results[sc.name + "." + std::to_string(sc.sizes[i]) + "." + kv.first] = kv.second;
            }
            std::printf("\n");

            if (0 != perSize[i].at("leak_bytes")) {
                leak = true;
                std::printf("  LEAK: %lld bytes not released in %s n=%d\n", perSize[i].at("leak_bytes"), sc.name.c_str(), sc.sizes[i]);
            }
        }

        const std::size_t last = sc.sizes.size() - 1;
        const double dn = sc.sizes[last] - sc.sizes[last - 1];

        for (const char* key : {"reg_bytes", "init_bytes", "exec_bytes", "total_bytes"}) {
            const double slope = (perSize[last].at(key) - perSize[last - 1].at(key)) / dn;

            std::printf("  per-unit %s: %.1f B\n", key, slope);
            results[sc.name + ".per_unit." + key] = static_cast<long long>(slope * 10.0 + (slope >= 0 ? 0.5 : -0.5));  // tenths of byte
        }
    }

    printOperationCosts();
    printSizeTable();

    if (!updateFile.empty()) {
        std::ofstream f(updateFile);

        f << "# hsmcpp memory baseline (requested heap bytes, 64-bit, STD dispatcher).\n"
             "# per_unit.* values are in 1/10 byte. Regenerate: memory_benchmark --update <file>\n";
        for (const auto& kv : results) {
            f << kv.first << " " << kv.second << "\n";
        }
        std::printf("\nbaseline written: %s (%zu values)\n", updateFile.c_str(), results.size());
    }

    int rc = leak ? 1 : 0;

    if (!checkFile.empty()) {
        const auto base = loadBaseline(checkFile);
        int regressions = 0;

        if (base.empty()) {
            std::printf("\nbaseline %s is empty or missing\n", checkFile.c_str());
            return 1;
        }

        for (const auto& kv : base) {
            const auto it = results.find(kv.first);

            if (it == results.end()) {
                std::printf("MISSING  %s (in baseline, not measured)\n", kv.first.c_str());
                ++regressions;
            } else {
                const long long allowed = static_cast<long long>(std::llabs(kv.second) * tolerancePct / 100.0) + slackFor(kv.first, slack);
                const long long diff = it->second - kv.second;

                if (diff > allowed) {
                    std::printf("REGRESSION %s: baseline=%lld now=%lld (+%lld, allowed +%lld)\n", kv.first.c_str(), kv.second, it->second, diff, allowed);
                    ++regressions;
                } else if (-diff > allowed) {
                    std::printf("improved   %s: baseline=%lld now=%lld (%lld) - consider updating baseline\n", kv.first.c_str(), kv.second, it->second, diff);
                }
            }
        }
        for (const auto& kv : results) {
            if (base.find(kv.first) == base.end()) {
                std::printf("NEW      %s (not in baseline)\n", kv.first.c_str());
                ++regressions;
            }
        }

        std::printf("\nbaseline check: %s (%d problem(s), tolerance %.1f%% + %lld B)\n", regressions ? "FAILED" : "OK", regressions, tolerancePct, slack);
        if (regressions) {
            rc = 1;
        }
    }

    return rc;
}
