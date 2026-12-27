// tiny.rs - no standard library, no libc, no runtime: just the kernel and us.
#![no_std]
#![no_main]

use core::arch::{asm, global_asm};
use core::panic::PanicInfo;

// The kernel jumps here with the stack pointer at argc. Align it and call Rust.
global_asm!(
    ".globl _start",
    "_start:",
    "    mov rdi, rsp",          // rdi = pointer to argc (first argument)
    "    and rsp, -16",          // the ABI wants a 16-byte-aligned stack at a call
    "    call rust_start",
    "    ud2",                   // rust_start never returns
);

unsafe fn syscall3(n: usize, a: usize, b: usize, c: usize) -> isize {
    let ret: isize;
    // SAFETY: the caller supplies a valid syscall number and arguments.
    unsafe {
        asm!("syscall", inlateout("rax") n as isize => ret,
             in("rdi") a, in("rsi") b, in("rdx") c,
             lateout("rcx") _, lateout("r11") _, options(nostack));
    }
    ret
}

fn write(fd: usize, buf: &[u8]) -> isize {
    // SAFETY: buf is a valid slice for its whole length. 1 = SYS_write.
    unsafe { syscall3(1, fd, buf.as_ptr() as usize, buf.len()) }
}

fn exit(code: usize) -> ! {
    // SAFETY: 60 = SYS_exit; it does not return.
    unsafe { syscall3(60, code, 0, 0) };
    loop {}
}

#[unsafe(no_mangle)]
extern "C" fn rust_start(sp: *const usize) -> ! {
    // SAFETY: the kernel put argc at sp, followed by argc argv pointers.
    let argc = unsafe { *sp };
    write(1, b"hello from a freestanding Rust binary\n");
    let digit = [b'0' + (argc % 10) as u8, b'\n'];
    write(1, b"argc = ");
    write(1, &digit);
    if argc > 3 {
        panic!("too many arguments");
    }
    exit(0)
}

#[panic_handler]
fn on_panic(_: &PanicInfo) -> ! {
    write(2, b"panic!\n");
    exit(101)
}
