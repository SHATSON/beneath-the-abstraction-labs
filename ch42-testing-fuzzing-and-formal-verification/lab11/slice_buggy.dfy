// slice_buggy.dfy - Lab 8's header check, transcribed with 16-bit arithmetic.
newtype u16 = x: int | 0 <= x < 65536

method EndOf(off: u16, len: u16) returns (end: u16)
{
  end := off + len;      // the C code's uint16_t end = off + len
}
