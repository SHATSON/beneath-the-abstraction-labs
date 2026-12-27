/* naive.pml - a "lock" made of a flag that is tested, then set, in two separate steps. */
bit locked = 0;
byte incs = 0;               /* processes inside the critical section */

active [2] proctype worker() {
    do
    :: true ->
        (locked == 0);       /* wait until the lock looks free */
        locked = 1;          /* ...then take it: not atomic with the test */
        incs++;
        assert(incs == 1);   /* mutual exclusion */
        incs--;
        locked = 0
    od
}
