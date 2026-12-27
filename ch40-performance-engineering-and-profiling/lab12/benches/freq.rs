// benches/freq.rs - Criterion benchmark for top_words on a fixed 1 MB pseudo-random text.
use criterion::{black_box, criterion_group, criterion_main, Criterion};

fn corpus() -> String {
    let syl = ["ka", "lo", "mi", "ne", "su", "ta", "ri", "vo"];
    let (mut x, mut s) = (7u64, String::new());
    while s.len() < 1_000_000 {
        x = x.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        for k in 0..((x >> 60) % 3 + 1) { s.push_str(syl[((x >> (8 * k + 20)) % 8) as usize]); }
        s.push(' ');
    }
    s
}

fn bench(c: &mut Criterion) {
    let text = corpus();
    c.bench_function("top_words 1MB", |b| b.iter(|| wordfreq::top_words(black_box(&text), 10)));
}

criterion_group!(benches, bench);
criterion_main!(benches);
