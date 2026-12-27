// server.go - an HTTP server that is fast except for a 500 ms stall every 5 seconds.
// The stall stands in for a stop-the-world GC pause or a lock held by a background job:
// a goroutine takes the world lock for 500 ms, and every request needs a read lock.
package main

import (
	"fmt"
	"net/http"
	"sync"
	"time"
)

var world sync.RWMutex

func main() {
	go func() {
		for {
			time.Sleep(4500 * time.Millisecond)
			world.Lock()
			time.Sleep(500 * time.Millisecond)
			world.Unlock()
		}
	}()
	http.HandleFunc("/", func(w http.ResponseWriter, r *http.Request) {
		world.RLock()
		defer world.RUnlock()
		fmt.Fprintln(w, "ok")
	})
	http.ListenAndServe("127.0.0.1:8080", nil)
}
