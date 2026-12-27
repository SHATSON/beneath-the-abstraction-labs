// main.go - Lab 9: the same cache workload as Lab 8, in Go, to measure the GOGC and GOMEMLIMIT trade-off.
// A live set of 1 million entries is updated at random for 30 million steps; every 10,000 steps the time of
// the batch is recorded.  At the end it prints the batch latencies and the runtime's own GC statistics.
package main

import (
	"fmt"
	"math/rand"
	"runtime"
	"sort"
	"time"
)

type Entry struct {
	key     int64
	payload []byte
}

func main() {
	const live, steps, batch = 1_000_000, 30_000_000, 10_000
	table := make([]*Entry, live)
	for i := range table {
		table[i] = &Entry{int64(i), make([]byte, 64)}
	}
	rnd := rand.New(rand.NewSource(1))
	batches := make([]time.Duration, 0, steps/batch)
	var sum int64
	t0 := time.Now()
	last := t0
	for s := 0; s < steps; s++ {
		i := rnd.Intn(live)
		sum += int64(table[i].payload[0])
		e := &Entry{int64(s), make([]byte, 64)}
		e.payload[0] = byte(s)
		table[i] = e
		if (s+1)%batch == 0 {
			now := time.Now()
			batches = append(batches, now.Sub(last))
			last = now
		}
	}
	total := time.Since(t0)
	sort.Slice(batches, func(a, b int) bool { return batches[a] < batches[b] })
	var ms runtime.MemStats
	runtime.ReadMemStats(&ms)
	var maxPause time.Duration
	for _, p := range ms.PauseNs {
		if time.Duration(p) > maxPause {
			maxPause = time.Duration(p)
		}
	}
	ms2 := func(d time.Duration) float64 { return float64(d) / 1e6 }
	fmt.Printf("checksum %d; %.0f ms; batch median %.2f ms, p99 %.2f ms, max %.2f ms; GCs %d, total pause %.1f ms, max pause %.2f ms, GC CPU %.1f%%, heap obtained from the OS (HeapSys) %d MB\n",
		sum, ms2(total), ms2(batches[len(batches)/2]), ms2(batches[len(batches)*99/100]), ms2(batches[len(batches)-1]),
		ms.NumGC, ms2(time.Duration(ms.PauseTotalNs)), ms2(maxPause), 100*ms.GCCPUFraction, ms.HeapSys>>20)
	runtime.KeepAlive(table)
}
