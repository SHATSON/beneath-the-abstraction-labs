// tokens.rs - a zero-copy tokenizer. Tokens are slices of the input, not copies; the
// lifetime parameter 'a records that no token may outlive the text it points into.

#[derive(Debug, PartialEq)]
pub enum Token<'a> {
    Ident(&'a str),
    Number(u64),
    Symbol(char),
}

pub struct Lexer<'a> {
    rest: &'a str,
}

impl<'a> Lexer<'a> {
    pub fn new(text: &'a str) -> Self {
        Lexer { rest: text }
    }
}

impl<'a> Iterator for Lexer<'a> {
    type Item = Result<Token<'a>, String>;

    fn next(&mut self) -> Option<Self::Item> {
        self.rest = self.rest.trim_start();
        let c = self.rest.chars().next()?;              // None at end of input
        let len = if c.is_ascii_alphabetic() || c == '_' {
            self.rest.find(|ch: char| !(ch.is_ascii_alphanumeric() || ch == '_')).unwrap_or(self.rest.len())
        } else if c.is_ascii_digit() {
            self.rest.find(|ch: char| !ch.is_ascii_digit()).unwrap_or(self.rest.len())
        } else {
            c.len_utf8()
        };
        let (word, rest) = self.rest.split_at(len);
        self.rest = rest;
        Some(if c.is_ascii_alphabetic() || c == '_' {
            Ok(Token::Ident(word))                        // borrowed from the input
        } else if c.is_ascii_digit() {
            word.parse().map(Token::Number).map_err(|e| format!("bad number {word:?}: {e}"))
        } else if "+-*/=();".contains(c) {
            Ok(Token::Symbol(c))
        } else {
            Err(format!("unexpected character {c:?}"))
        })
    }
}

fn main() {
    let source = String::from("let total_2 = (price + 42) * qty;");
    let tokens: Result<Vec<_>, _> = Lexer::new(&source).collect();
    for t in tokens.unwrap() {
        println!("{t:?}");
    }
    println!("{:?}", Lexer::new("x = 99999999999999999999").last());
    println!("{:?}", Lexer::new("a $ b").nth(1));
}
