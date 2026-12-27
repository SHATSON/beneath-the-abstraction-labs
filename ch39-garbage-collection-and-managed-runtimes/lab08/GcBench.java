// GcBench.java - Lab 8: a cache-like workload for comparing OpenJDK's collectors.
// A live set of 1 million small entries in an array (about 100 MB) is updated at random: each step replaces
// one entry with a new one (a byte[64] plus a small object), so the old one becomes garbage.  Every 10,000
// steps the program records how long those steps took; a long batch means the program was stopped.
import java.util.*;

public class GcBench {
    static final class Entry { final long key; final byte[] payload; Entry(long k) { key = k; payload = new byte[64]; payload[0] = (byte) k; } }
    public static void main(String[] args) {
        int live = 1_000_000, steps = Integer.parseInt(args.length > 0 ? args[0] : "30000000"), batch = 10_000;
        Entry[] table = new Entry[live];
        SplittableRandom rnd = new SplittableRandom(1);
        for (int i = 0; i < live; i++) table[i] = new Entry(i);
        long[] batches = new long[steps / batch];
        long sum = 0, t0 = System.nanoTime(), last = t0;
        for (int s = 0; s < steps; s++) {
            int i = rnd.nextInt(live);
            sum += table[i].payload[0];
            table[i] = new Entry(s);
            if ((s + 1) % batch == 0) { long now = System.nanoTime(); batches[s / batch] = now - last; last = now; }
        }
        double total = (System.nanoTime() - t0) / 1e6;
        long[] b = batches.clone(); Arrays.sort(b);
        System.out.printf("checksum %d; %d steps in %.0f ms; batch of %d steps: median %.2f ms, p99 %.2f ms, max %.2f ms%n",
            sum, steps, total, batch, b[b.length / 2] / 1e6, b[(int) (b.length * 0.99)] / 1e6, b[b.length - 1] / 1e6);
    }
}
