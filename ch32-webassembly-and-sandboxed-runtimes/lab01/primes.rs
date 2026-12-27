// primes.rs - the same sieve in Rust, built natively and for wasm32-wasip1.
// Build (native): rustc-1.97 -O primes.rs -o primes-rs
// Build (Wasm):   rustc-1.97 -O --target wasm32-wasip1 primes.rs -o primes-rs.wasm
use std::env;

fn count_primes(n: usize) -> usize {
    let mut composite = vec![false; n];
    let mut count = 0;
    for i in 2..n {
        if composite[i] { continue; }
        count += 1;
        let mut j = i * i;
        while j < n { composite[j] = true; j += i; }
    }
    count
}

fn main() {
    let n: usize = env::args().nth(1).and_then(|s| s.parse().ok()).unwrap_or(10_000_000);
    println!("primes below {}: {} (pointer width {} bits)", n, count_primes(n), usize::BITS);
}
