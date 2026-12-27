// tb_alu.cpp - Verilator testbench: compare the Verilog ALU with a C++ reference model.
#include <cstdint>
#include <cstdio>
#include <random>
#include "Valu.h"

static uint32_t model(unsigned op, uint32_t a, uint32_t b)
{
    unsigned sh = b & 31;
    switch (op) {
    case 0x0: return a + b;
    case 0x8: return a - b;
    case 0x1: return a << sh;
    case 0x2: return (int32_t)a < (int32_t)b;
    case 0x3: return a < b;
    case 0x4: return a ^ b;
    case 0x5: return a >> sh;
    case 0xD: return (uint32_t)((int32_t)a >> sh);   // arithmetic on GCC/Clang (and in C++20)
    case 0x6: return a | b;
    case 0x7: return a & b;
    default:  return 0;
    }
}

int main()
{
    Valu alu;
    const unsigned ops[] = { 0x0, 0x8, 0x1, 0x2, 0x3, 0x4, 0x5, 0xD, 0x6, 0x7 };
    const char *names[16] = { "add", "sll", "slt", "sltu", "xor", "srl", "or", "and",
                              "sub", "?", "?", "?", "?", "sra", "?", "?" };
    // Edge values first: where arithmetic bugs live.
    const uint32_t edges[] = { 0, 1, 2, 31, 32, 0x7fffffff, 0x80000000, 0x80000001,
                               0xfffffffe, 0xffffffff, 0x55555555, 0xaaaaaaaa };
    std::mt19937 rng(12345);
    long cases = 0, errors = 0;

    auto check = [&](unsigned op, uint32_t a, uint32_t b) {
        alu.op = op; alu.a = a; alu.b = b;
        alu.eval();                                   // combinational: just evaluate
        uint32_t want = model(op, a, b);
        cases++;
        if (alu.y != want && errors++ < 5)
            std::printf("FAIL %-4s a=%08x b=%08x  got %08x want %08x\n", names[op], a, b, alu.y, want);
    };

    for (unsigned op : ops) {
        for (uint32_t a : edges) for (uint32_t b : edges) check(op, a, b);
        for (int i = 0; i < 1000000; i++) check(op, rng(), rng());
    }
    std::printf("%ld cases, %ld errors\n", cases, errors);
    return errors != 0;
}
