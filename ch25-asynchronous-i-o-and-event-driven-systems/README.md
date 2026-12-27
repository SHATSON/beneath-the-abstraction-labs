# Chapter 25: Asynchronous I/O and Event-Driven Systems

Source files for the labs in chapter 25 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## examples — files from the chapter's sections

- `examples/echoload.c`
- `examples/net.h`

## lab01 — Lab 1: a blocking echo server, then a thread per connection (Foundation)

- `lab01/blocking.c`
- `lab01/threaded.c`

## lab02 — Lab 2: select and poll, and where they stop scaling (Foundation)

- `lab02/idlers.c`
- `lab02/pollsrv.c`
- `lab02/selectsrv.c`

## lab03 — Lab 3: epoll, level-triggered and edge-triggered (Core)

- `lab03/epollsrv.c`

## lab04 — Lab 4: load-testing every server, and what the latency numbers mean (Core)

- `lab04/grid.sh`

## lab05 — Lab 5: a reactor with timers (Core)

- `lab05/reactor.h`
- `lab05/timedecho.c`

## lab06 — Lab 6: the event loop on io_uring, with multishot accept and receive (Challenge)

- `lab06/uringsrv.c`

## lab07 — Lab 7: an HTTP/1.1 server on the event loop (Core)

- `lab07/httpd.c`

## lab08 — Lab 8: libuv, a file watcher and a TCP proxy (Core)

- `lab08/uvproxy.c`
- `lab08/uvwatch.c`

## lab10 — Lab 10: stackless coroutines, by compiler and by hand (Challenge)

- `lab10/coecho.cpp`
- `lab10/coecho_c.c`
- `lab10/locals.c`

## lab11 — Lab 11: backpressure and graceful shutdown (Challenge)

- `lab11/httpd2.c`

## lab12 — Lab 12: benchmarking against nginx, and explaining the difference (Challenge)

- `lab12/nginx.conf`
