// padded.rs - the disjoint-halves counter again, with each cell on its own cache line.
use std::thread;
use std::time::Instant;
const N: u64 = 10_000_000;

#[derive(Default)]
#[repr(align(64))]                     // one 64-byte cache line per counter
struct Padded(u64);

fn main() {
    for _ in 0..2 {
        let t = Instant::now();
        let mut cells = [0u64; 2];                       // 16 bytes: one cache line
        let (l, r) = cells.split_at_mut(1);
        thread::scope(|s| {
            s.spawn(|| for _ in 0..N { l[0] = std::hint::black_box(l[0] + 1); });
            s.spawn(|| for _ in 0..N { r[0] = std::hint::black_box(r[0] + 1); });
        });
        let a = t.elapsed().as_secs_f64() * 1e3;

        let t = Instant::now();
        let mut cells: [Padded; 2] = Default::default();  // 128 bytes: two lines
        let (l, r) = cells.split_at_mut(1);
        thread::scope(|s| {
            s.spawn(|| for _ in 0..N { l[0].0 = std::hint::black_box(l[0].0 + 1); });
            s.spawn(|| for _ in 0..N { r[0].0 = std::hint::black_box(r[0].0 + 1); });
        });
        let b = t.elapsed().as_secs_f64() * 1e3;
        println!("same line: {a:5.1} ms   padded: {b:5.1} ms   (totals {} {})",
                 cells[0].0 + cells[1].0, 2 * N);
    }
}
