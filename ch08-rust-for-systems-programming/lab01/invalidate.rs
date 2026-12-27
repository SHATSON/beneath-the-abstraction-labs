// invalidate.rs - pushing to a vector while holding a reference into it. It does not compile.
fn main() {
    let mut v = vec![1, 2, 3];
    let first = &v[0];                    // shared borrow of v
    v.push(4);                            // mutable borrow while `first` is still alive
    println!("first = {}", first);
}
