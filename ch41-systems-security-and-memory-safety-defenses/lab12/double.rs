// double.rs - double free: free the same Box twice.
fn main() {
    let b = Box::new(42);
    drop(b);
    drop(b);
}
