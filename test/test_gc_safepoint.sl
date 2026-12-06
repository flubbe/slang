import std;

import gc;

struct S {
    s: str
};

struct T {
    s: S
};

fn main(args: str[]) -> i32 {
    let runs_before: i32 = gc::run_count();

    let i: i32 = 0;
    let t: T;

    // NOTE This loop intentionally makes no function calls, so that the
    //      garbage collector can only run at branch safepoints. Without
    //      branch safepoints, an allocation-heavy loop would never collect.
    while(i < 200000) {
        t = T {
            s: S {
                "Test"
            }
        };
        ++i;
    }

    let runs_after: i32 = gc::run_count();
    let runs: i32 = runs_after - runs_before;

    // NOTE Without branch safepoints, the collector would only run at the
    //      call above, i.e., exactly once. The loop allocates several times
    //      the GC threshold, so at least two runs are expected.
    std::assert(runs >= 2, std::format!("expected at least 2 GC runs in the allocation loop, got {}", runs));

    std::println(std::format!("GC runs during allocation loop: {}", runs));

    return 0;
}
