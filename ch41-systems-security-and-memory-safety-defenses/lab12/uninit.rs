// uninit.rs - read a variable before it is initialised on every path.
fn main() {
    let n = std::env::args().count();
    let x: i32;
    if n > 3 { x = 1; }
    println!("{}", x);
}
