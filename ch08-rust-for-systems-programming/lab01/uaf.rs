// uaf.rs - C's use-after-free, written in Rust. It does not compile.
fn main() {
    let name = String::from("alice");   // heap allocation, owned by `name`
    let moved = name;                     // ownership moves; `name` is no longer usable
    drop(moved);                          // the String is freed here
    println!("{}", name);                 // use after move (and after free)
}
