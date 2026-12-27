/* peterson.pml - Peterson's algorithm for two processes, with a progress label for liveness. */
bool want[2];
byte turn = 0;
byte incs = 0;

active [2] proctype worker() {
    byte me = _pid, other = 1 - _pid;
    do
    :: true ->
        want[me] = true;
        turn = other;                          /* politely let the other go first */
        (want[other] == false || turn == me);  /* wait */
cs:     incs++;
        assert(incs == 1);
        incs--;
        want[me] = false
    od
}

/* liveness: whenever worker 0 wants in, it eventually gets in */
ltl p0_enters { [] (want[0] -> <> worker[0]@cs) }
