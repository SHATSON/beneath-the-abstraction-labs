// race.rs - two threads incrementing the same counter without synchronisation.
fn main() {
    let mut count = 0;
    let t = std::thread::spawn(|| { for _ in 0..1000 { count += 1; } });
    for _ in 0..1000 { count += 1; }
    t.join().unwrap();
    println!("{}", count);
}
