// coecho.cpp - echo server where each connection is a C++20 coroutine, resumed by an epoll loop.
// Usage: ./coecho PORT
#include <coroutine>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

static int ep;
static long frames, frame_bytes;			// coroutine frames allocated, total size

// A fire-and-forget coroutine type: starts immediately, frees its frame when it finishes.
struct task {
	struct promise_type {
		task get_return_object() { return {}; }
		std::suspend_never initial_suspend() noexcept { return {}; }
		std::suspend_never final_suspend() noexcept { return {}; }
		void return_void() {}
		void unhandled_exception() { std::abort(); }
		static void *operator new(size_t n) { frames++; frame_bytes += n; return std::malloc(n); }
		static void operator delete(void *p) { std::free(p); }
	};
};

// co_await readable(fd): suspend until epoll says fd can be read, then resume.
struct readable {
	int fd;
	bool await_ready() const noexcept { return false; }
	void await_suspend(std::coroutine_handle<> h) const {
		epoll_event e{};
		e.events = EPOLLIN | EPOLLONESHOT;		// one wake-up per wait
		e.data.ptr = h.address();			// the coroutine itself is the callback
		if (epoll_ctl(ep, EPOLL_CTL_MOD, fd, &e) < 0) epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e);
	}
	void await_resume() const noexcept {}
};

static void write_all(int fd, const char *b, ssize_t n)	// blocking-on-EAGAIN shortcut, as in net.h
{
	while (n > 0) { ssize_t w = write(fd, b, n); if (w > 0) { b += w; n -= w; } else if (errno != EAGAIN) return; }
}

// The whole per-connection protocol, written as straight-line code.
static task echo(int fd)
{
	char buf[4096];					// lives in the coroutine frame, not on a stack
	for (;;) {
		co_await readable{fd};
		ssize_t n;
		while ((n = read(fd, buf, sizeof buf)) > 0) write_all(fd, buf, n);
		if (n == 0 || (n < 0 && errno != EAGAIN)) break;
	}
	close(fd);					// also removes it from the epoll set
}

static task acceptor(int lfd)
{
	for (;;) {
		co_await readable{lfd};
		int fd;
		while ((fd = accept4(lfd, nullptr, nullptr, SOCK_NONBLOCK)) >= 0) {
			int one = 1;
			setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
			echo(fd);				// runs until its first co_await, then returns here
		}
	}
}

int main(int argc, char **argv)
{
	int port = argc > 1 ? atoi(argv[1]) : 9400, one = 1;
	int lfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
	setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	sockaddr_in a{};
	a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (bind(lfd, (sockaddr *)&a, sizeof a) < 0 || listen(lfd, 4096) < 0) { perror("listen"); return 1; }
	ep = epoll_create1(0);
	acceptor(lfd);
	epoll_event ev[256];
	long last = 0;
	for (;;) {					// the scheduler: resume whichever coroutine is ready
		int k = epoll_wait(ep, ev, 256, 1000);
		for (int i = 0; i < k; i++) std::coroutine_handle<>::from_address(ev[i].data.ptr).resume();
		if (frames != last) { printf("%ld coroutine frames so far, %ld bytes each\n", frames, frame_bytes / frames); fflush(stdout); last = frames; }
	}
}
