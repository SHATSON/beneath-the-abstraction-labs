// lib.rs - the Rust implementation of lab:text/analyze, built for wasm32-unknown-unknown and
// wrapped into a component with wasm-tools. wit-bindgen generates the Guest trait from text.wit.
wit_bindgen::generate!({ path: "../wit", world: "plugin" });

use exports::lab::text::analyze::{Guest, Stats};

struct Plugin;

impl Guest for Plugin {
    fn analyze(text: String) -> Stats {
        let words: Vec<&str> = text.split_whitespace().collect();
        let longest = words.iter().max_by_key(|w| w.chars().count()).copied().unwrap_or("");
        Stats { words: words.len() as u32, chars: text.chars().count() as u32, longest: longest.to_string() }
    }
    fn shout(text: String) -> String {
        format!("{}! (from Rust)", text.to_uppercase())
    }
}

export!(Plugin);
