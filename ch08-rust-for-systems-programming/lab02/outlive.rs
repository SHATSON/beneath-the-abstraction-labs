// outlive.rs - keep a token after the text it points into has been freed. Rejected.
#[path = "tokens.rs"]
#[allow(dead_code)]
mod tokens;
use tokens::{Lexer, Token};

fn main() {
    let first: Token;
    {
        let source = String::from("transient");
        first = Lexer::new(&source).next().unwrap().unwrap();
    }                                    // `source` is freed here
    println!("{first:?}");               // ...but `first` would still point into it
}
