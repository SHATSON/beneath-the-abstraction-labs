#![no_main]
// fuzz_target_1.rs - the same harness as Chapter 7's libFuzzer target.
use libfuzzer_sys::fuzz_target;

fuzz_target!(|data: &[u8]| {
    let (mut key, mut val) = ([0u8; 16], [0u8; 32]);
    let _ = kv::parse_kv(data, &mut key, &mut val);
});
