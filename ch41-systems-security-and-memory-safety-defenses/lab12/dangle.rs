// dangle.rs - return a pointer to a local variable (use after return).
fn label() -> &'static str {
    let s = String::from("local");
    &s
}
fn main() { println!("{}", label()); }
