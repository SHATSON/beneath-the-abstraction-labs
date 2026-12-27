// counters.rs - four correct ways to count from two threads, and what each costs.
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::Instant;

const N: u64 = 10_000_000;

fn timed(name: &str, f: impl FnOnce() -> u64) {
    let t = Instant::now();
    let total = f();
    println!("{name:<24} total {total:>9} (expected {})  {:7.1} ms", 2 * N, t.elapsed().as_secs_f64() * 1e3);
}

fn main() {
    // 1. A mutex shared through a reference-counted pointer.
    timed("Arc<Mutex<u64>>", || {
        let c = Arc::new(Mutex::new(0u64));
        let hs: Vec<_> = (0..2).map(|_| {
            let c = Arc::clone(&c);
            thread::spawn(move || for _ in 0..N { *c.lock().unwrap() += 1; })
        }).collect();
        for h in hs { h.join().unwrap(); }
        let total = *c.lock().unwrap();
        total
    });

    // 2. An atomic: no lock, but the cache line still moves between cores.
    timed("AtomicU64 (relaxed)", || {
        let c = AtomicU64::new(0);
        thread::scope(|s| {                    // scoped threads may borrow local variables
            for _ in 0..2 { s.spawn(|| for _ in 0..N { c.fetch_add(1, Ordering::Relaxed); }); }
        });
        c.load(Ordering::Relaxed)
    });

    // 3. Each thread counts privately and returns its count: no sharing at all.
    timed("per-thread, then sum", || {
        thread::scope(|s| {
            let hs: Vec<_> = (0..2).map(|_| s.spawn(|| {
                let mut local = 0u64;
                for _ in 0..N { local = std::hint::black_box(local + 1); }
                local
            })).collect();
            hs.into_iter().map(|h| h.join().unwrap()).sum()
        })
    });

    // 4. Split a mutable slice into disjoint halves: the borrow checker proves no overlap.
    timed("disjoint &mut halves", || {
        let mut cells = [0u64; 2];
        let (left, right) = cells.split_at_mut(1);
        thread::scope(|s| {
            s.spawn(|| for _ in 0..N { left[0] = std::hint::black_box(left[0] + 1); });
            s.spawn(|| for _ in 0..N { right[0] = std::hint::black_box(right[0] + 1); });
        });
        cells.iter().sum()
    });
}
