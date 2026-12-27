// slice.dfy - a verified version of Lab 8's header_sum slice computation.
newtype u16 = x: int | 0 <= x < 65536

// Specification: the mathematical sum of a[lo..hi).
function Sum(a: seq<int>, lo: int, hi: int): int
  requires 0 <= lo <= hi <= |a|
  decreases hi - lo
{
  if lo == hi then 0 else a[lo] + Sum(a, lo + 1, hi)
}

// The sum is built from the front by the loop, so we need Sum split at its last element.
lemma SumExtend(a: seq<int>, lo: int, hi: int)
  requires 0 <= lo < hi <= |a|
  ensures Sum(a, lo, hi) == Sum(a, lo, hi - 1) + a[hi - 1]
  decreases hi - lo
{
  if lo < hi - 1 { SumExtend(a, lo + 1, hi); }
}

// Returns -1 for an invalid slice, otherwise the sum of table[off .. off+len).
method SliceSum(table: array<int>, off: u16, len: u16) returns (s: int)
  requires table.Length == 64
  ensures (off as int) + (len as int) > 64 ==> s == -1
  ensures (off as int) + (len as int) <= 64 ==>
            s == Sum(table[..], off as int, off as int + len as int)
{
  var end: int := off as int + len as int;    // compute in unbounded int: no wrap
  if end > table.Length { return -1; }
  s := 0;
  var i: int := off as int;
  while i != end
    invariant off as int <= i <= end
    invariant s == Sum(table[..], off as int, i)
    decreases end - i
  {
    SumExtend(table[..], off as int, i + 1);
    s := s + table[i];
    i := i + 1;
  }
}

method Main() {
  var t := new int[64](i => i + 1);              // 1, 2, ..., 64
  var a := SliceSum(t, 0, 4);                    // 1+2+3+4
  var b := SliceSum(t, 60, 4);                   // 61+62+63+64
  var c := SliceSum(t, 11826, 53758);            // Lab 8's wrapping header
  var d := SliceSum(t, 64, 0);                   // empty slice at the end
  print a, " ", b, " ", c, " ", d, "\n";
}
