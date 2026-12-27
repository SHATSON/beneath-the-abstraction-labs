// uaf.rs - use after free: keep a reference into a String, then free the String.
fn main() {
    let s = String::from("temporary");
    let first = &s[0..1];
    drop(s);                       // frees the heap buffer
    println!("{}", first);         // would read freed memory
}
