/* ooo.c - an out-of-order "limit study": how fast could this instruction trace run on a
 * machine of a given width, window (reorder buffer) size and branch predictor?
 * Each instruction is placed at the earliest cycle the machine's rules allow:
 *   dispatch: in program order, at most W per cycle, only if the ROB has a free entry,
 *             and not before a mispredicted branch has resolved (plus a refill penalty)
 *   execute:  as soon as its source registers (and, for loads, the last store to the same
 *             word) are ready; unlimited functional units
 *   retire:   in program order, at most W per cycle, after it completes
 * Trace format (insns.txt): pc instruction data-address taken   (all hex but taken) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t pc, insn, addr; uint8_t taken; } ins_t;

enum { LAT_ALU = 1, LAT_LOAD = 4, REFILL = 10 };   /* L1-hit load; front-end refill cycles */

static ins_t *tr;
static size_t n;

static long simulate(int W, int ROB, int perfect_bp, int in_order)
{
    long *disp = malloc(n * sizeof *disp), *ret = malloc(n * sizeof *ret);
    long reg_ready[32] = {0};
    uint8_t bht[1024];
    memset(bht, 1, sizeof bht);
    enum { MEMH = 1 << 16 };
    static long store_ready[MEMH];              /* when the last store to each word completes */
    memset(store_ready, 0, sizeof store_ready);
    long fetch_ok = 0, last_issue = 0;

    for (size_t i = 0; i < n; i++) {
        uint32_t x = tr[i].insn, op = x & 0x7f;
        unsigned rd = (x >> 7) & 31, rs1 = (x >> 15) & 31, rs2 = (x >> 20) & 31;
        int uses1 = op != 0x37 && op != 0x17 && op != 0x6f;
        int uses2 = op == 0x33 || op == 0x63 || op == 0x23;
        int writes = rd != 0 && op != 0x63 && op != 0x23;

        long d = fetch_ok;                                   /* front end ready */
        if (i >= (size_t)W && d < disp[i - W] + 1) d = disp[i - W] + 1;   /* width */
        if (i > 0 && d < disp[i - 1]) d = disp[i - 1];                     /* in order */
        if (i >= (size_t)ROB && d < ret[i - ROB]) d = ret[i - ROB];        /* ROB full */
        disp[i] = d;

        long s = d + 1;
        if (uses1 && rs1 && s < reg_ready[rs1]) s = reg_ready[rs1];
        if (uses2 && rs2 && s < reg_ready[rs2]) s = reg_ready[rs2];
        unsigned w = (tr[i].addr >> 2) & (MEMH - 1);
        if (op == 0x03 && s < store_ready[w]) s = store_ready[w];          /* store -> load */
        if (in_order && s < last_issue) s = last_issue;     /* no overtaking: in-order issue */
        last_issue = s;
        long c = s + (op == 0x03 ? LAT_LOAD : LAT_ALU);
        if (writes) reg_ready[rd] = c;
        if (op == 0x23) store_ready[w] = c;

        long r = c;
        if (i > 0 && r < ret[i - 1]) r = ret[i - 1];
        if (i >= (size_t)W && r < ret[i - W] + 1) r = ret[i - W] + 1;
        ret[i] = r;

        /* Control flow: a wrong guess means the front end restarts after the branch resolves. */
        int mispredict = 0;
        if (op == 0x63) {
            unsigned b = (tr[i].pc >> 2) & 1023;
            int guess = bht[b] >= 2;
            if (tr[i].taken) { if (bht[b] < 3) bht[b]++; } else if (bht[b] > 0) bht[b]--;
            mispredict = !perfect_bp && guess != tr[i].taken;
        }
        if (op == 0x67) mispredict = !perfect_bp;      /* jalr (returns): no predictor here */
        if (mispredict) fetch_ok = c + REFILL;
    }
    long total = ret[n - 1] + 1;
    free(disp); free(ret);
    return total;
}

int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "insns.txt", "r");
    if (!f) { perror("trace"); return 1; }
    size_t cap = 1 << 19;
    tr = malloc(cap * sizeof *tr);
    unsigned pc, insn, addr, t;
    while (fscanf(f, "%x %x %x %u", &pc, &insn, &addr, &t) == 4) {
        if (n == cap) tr = realloc(tr, (cap *= 2) * sizeof *tr);
        tr[n++] = (ins_t){ pc, insn, addr, (uint8_t)t };
    }
    printf("%zu instructions\n\n", n);

    printf("in-order issue, bimodal predictor:\n");
    for (int W = 1; W <= 4; W *= 2)
        printf("  width %d                         IPC %.2f\n", W, (double)n / simulate(W, 64, 0, 1));

    printf("\nout-of-order, bimodal predictor (IPC):\n  width   ROB=16  ROB=64  ROB=256  ROB=512\n");
    for (int W = 1; W <= 8; W *= 2) {
        printf("  %5d", W);
        int robs[] = { 16, 64, 256, 512 };
        for (int k = 0; k < 4; k++) printf("  %6.2f ", (double)n / simulate(W, robs[k], 0, 0));
        printf("\n");
    }
    printf("\nout-of-order, perfect prediction (IPC):\n  width   ROB=16  ROB=64  ROB=256  ROB=512\n");
    for (int W = 1; W <= 8; W *= 2) {
        printf("  %5d", W);
        int robs[] = { 16, 64, 256, 512 };
        for (int k = 0; k < 4; k++) printf("  %6.2f ", (double)n / simulate(W, robs[k], 1, 0));
        printf("\n");
    }
    printf("\ndataflow limit (width and ROB 1,000,000, perfect prediction): IPC %.2f\n",
           (double)n / simulate(1000000, 1000000, 1, 0));
    return 0;
}
