// enums.rs - Rust enums as tagged unions: their layout, the "niche" optimization, and a
// protocol state machine whose every transition the compiler checks.
use std::mem::size_of;
use std::num::NonZeroU32;

#[allow(dead_code)]
enum Shape { Circle { r: f64 }, Rect { w: f64, h: f64 }, Empty }

// A tiny line protocol: "HELO name", then any number of "MSG text", then "QUIT".
#[derive(Debug, Clone, Copy, PartialEq)]
enum State { Start, Greeted, Closed }

#[derive(Debug)]
enum Command<'a> { Helo(&'a str), Msg(&'a str), Quit }

fn parse(line: &str) -> Option<Command<'_>> {
    let (verb, arg) = line.split_once(' ').unwrap_or((line, ""));
    match verb {
        "HELO" if !arg.is_empty() => Some(Command::Helo(arg)),
        "MSG" => Some(Command::Msg(arg)),
        "QUIT" => Some(Command::Quit),
        _ => None,
    }
}

// Every (state, command) pair must be handled: the match is checked for exhaustiveness.
fn step(state: State, cmd: &Command) -> Result<State, String> {
    match (state, cmd) {
        (State::Start, Command::Helo(name)) => { println!("  hello, {name}"); Ok(State::Greeted) }
        (State::Start, _) => Err("must say HELO first".into()),
        (State::Greeted, Command::Msg(text)) => { println!("  message: {text}"); Ok(State::Greeted) }
        (State::Greeted, Command::Quit) => Ok(State::Closed),
        (State::Greeted, Command::Helo(_)) => Err("already greeted".into()),
        (State::Closed, _) => Err("connection closed".into()),
    }
}

fn main() {
    println!("size_of::<Shape>()             = {}", size_of::<Shape>());
    println!("size_of::<&u8>()               = {}", size_of::<&u8>());
    println!("size_of::<Option<&u8>>()       = {}", size_of::<Option<&u8>>());
    println!("size_of::<Box<u8>>()           = {}", size_of::<Box<u8>>());
    println!("size_of::<Option<Box<u8>>>()   = {}", size_of::<Option<Box<u8>>>());
    println!("size_of::<u32>()               = {}", size_of::<u32>());
    println!("size_of::<Option<u32>>()       = {}", size_of::<Option<u32>>());
    println!("size_of::<Option<NonZeroU32>>() = {}", size_of::<Option<NonZeroU32>>());
    println!("size_of::<Option<State>>()     = {}", size_of::<Option<State>>());

    for session in [&["HELO alice", "MSG hi", "MSG bye", "QUIT"][..], &["MSG too early"], &["HELO bob", "QUIT", "MSG late"]] {
        println!("session {session:?}");
        let mut state = State::Start;
        for line in session {
            let Some(cmd) = parse(line) else { println!("  syntax error: {line}"); break };
            match step(state, &cmd) {
                Ok(s) => state = s,
                Err(e) => { println!("  protocol error: {e}"); break }
            }
        }
        println!("  final state: {state:?}");
    }
}
