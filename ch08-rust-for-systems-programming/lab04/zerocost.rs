// zerocost.rs - do iterators, closures and bounds checks cost anything?
use std::hint::black_box;
use std::time::Instant;

// 1. Sum of squares of the even elements: an iterator chain...
#[inline(never)]
pub fn iter_style(v: &[u32]) -> u64 {
    v.iter().filter(|&&x| x % 2 == 0).map(|&x| x as u64 * x as u64).sum()
}

// ...and the same thing as a C-style loop.
#[inline(never)]
pub fn loop_style(v: &[u32]) -> u64 {
    let mut s = 0u64;
    let mut i = 0;
    while i < v.len() {
        let x = v[i];
        if x % 2 == 0 { s += x as u64 * x as u64; }
        i += 1;
    }
    s
}

// 2. Element-wise add. Indexing b[i] needs a bounds check, because the compiler
//    can't know b is as long as a...
#[inline(never)]
pub fn add_indexed(a: &[f32], b: &[f32], out: &mut [f32]) {
    for i in 0..a.len() {
        out[i] = a[i] + b[i];
    }
}

// ...zip stops at the shortest slice, so there is nothing to check.
#[inline(never)]
pub fn add_zipped(a: &[f32], b: &[f32], out: &mut [f32]) {
    for ((o, x), y) in out.iter_mut().zip(a).zip(b) {
        *o = x + y;
    }
}

// ...or check once, up front, and let the optimizer remove the checks in the loop.
#[inline(never)]
pub fn add_hoisted(a: &[f32], b: &[f32], out: &mut [f32]) {
    let n = a.len();
    let (b, out) = (&b[..n], &mut out[..n]);      // panics here if too short, not in the loop
    for i in 0..n {
        out[i] = a[i] + b[i];
    }
}

fn time<F: FnMut()>(name: &str, reps: u32, mut f: F) {
    f();                                            // warm up
    let mut best = f64::MAX;
    for _ in 0..5 {
        let t = Instant::now();
        for _ in 0..reps { f(); }
        best = best.min(t.elapsed().as_secs_f64() / reps as f64);
    }
    println!("{name:<28} {:8.1} us", best * 1e6);
}

fn main() {
    let v: Vec<u32> = (0..1_000_000).collect();
    assert_eq!(iter_style(&v), loop_style(&v));
    time("sum of even squares, iter", 200, || { black_box(iter_style(black_box(&v))); });
    time("sum of even squares, loop", 200, || { black_box(loop_style(black_box(&v))); });

    let a = vec![1.0f32; 100_000];
    let b = vec![2.0f32; 100_000];
    let mut out = vec![0.0f32; 100_000];
    time("add, indexed", 2000, || add_indexed(black_box(&a), black_box(&b), black_box(&mut out)));
    time("add, zipped", 2000, || add_zipped(black_box(&a), black_box(&b), black_box(&mut out)));
    time("add, hoisted check", 2000, || add_hoisted(black_box(&a), black_box(&b), black_box(&mut out)));
    assert!(out.iter().all(|&x| x == 3.0));
}
