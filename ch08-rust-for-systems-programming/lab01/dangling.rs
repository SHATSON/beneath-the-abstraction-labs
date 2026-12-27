// dangling.rs - returning a pointer to a local variable, as in C. It does not compile.
fn first_word_upper(text: &str) -> &str {
    let owned = text.to_uppercase();      // a new String, owned by this function
    owned.split(' ').next().unwrap()      // a slice of it... which dies at the closing brace
}

fn main() {
    println!("{}", first_word_upper("hello world"));
}
