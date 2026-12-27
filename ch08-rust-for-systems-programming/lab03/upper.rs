// upper.rs - Chapter 7's copy_upper in Rust: early returns everywhere, and no leaks,
// because every resource is closed by its destructor (Drop) on every path.
use std::fmt;
use std::fs::{self, File};
use std::io::{self, BufWriter, Read, Write};

#[derive(Debug)]
enum CopyError {
    Open { path: String, source: io::Error },
    Read(io::Error),
    Write(io::Error),
}

impl fmt::Display for CopyError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            CopyError::Open { path, source } => write!(f, "cannot open {path}: {source}"),
            CopyError::Read(e) => write!(f, "read failed: {e}"),
            CopyError::Write(e) => write!(f, "write failed: {e}"),
        }
    }
}

impl std::error::Error for CopyError {}

fn open(path: &str, write: bool) -> Result<File, CopyError> {
    let r = if write { File::create(path) } else { File::open(path) };
    r.map_err(|source| CopyError::Open { path: path.to_string(), source })
}

fn copy_upper(in_path: &str, out_path: &str) -> Result<u64, CopyError> {
    let mut input = open(in_path, false)?;            // `?`: return the error to the caller
    let mut output = BufWriter::new(open(out_path, true)?);
    let mut buf = vec![0u8; 4096];
    let mut total = 0;
    loop {
        let n = input.read(&mut buf).map_err(CopyError::Read)?;
        if n == 0 { break; }
        buf[..n].make_ascii_uppercase();
        output.write_all(&buf[..n]).map_err(CopyError::Write)?;
        total += n as u64;
    }
    output.flush().map_err(CopyError::Write)?;       // like checking fclose: data reached the file
    Ok(total)
}                                                    // input, output, buf: all dropped here

fn open_fds() -> usize {
    fs::read_dir("/proc/self/fd").map(|d| d.count()).unwrap_or(0)
}

fn main() {
    fs::write("in.txt", "hello, error paths\n".repeat(1000)).unwrap();
    let cases = [
        ("in.txt", "out.txt"),                 // works
        ("missing.txt", "out.txt"),            // first open fails
        ("in.txt", "no/such/dir/out.txt"),     // second open fails: input must be closed
        ("in.txt", "/dev/full"),               // every write fails with ENOSPC
    ];
    for (i, o) in cases {
        let before = open_fds();
        let result = copy_upper(i, o);
        let leaked = open_fds() as isize - before as isize;
        match result {
            Ok(n) => println!("{i} -> {o}: copied {n} bytes, fd change {leaked:+}"),
            Err(e) => println!("{i} -> {o}: error: {e}, fd change {leaked:+}"),
        }
    }
}
