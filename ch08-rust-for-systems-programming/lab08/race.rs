// race.rs - Chapter 7's racy counter, written in Rust. It does not compile.
use std::thread;

fn main() {
    let mut counter: u64 = 0;
    let a = thread::spawn(|| for _ in 0..10_000_000 { counter += 1; });
    let b = thread::spawn(|| for _ in 0..10_000_000 { counter += 1; });
    a.join().unwrap();
    b.join().unwrap();
    println!("{counter}");
}
