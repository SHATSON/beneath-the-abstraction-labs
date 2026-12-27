/* server.c - an HTTP server in a Wasm module. It uses WAMR's WASI socket extension
 * (wasi_socket_ext.h), which implements socket/bind/listen/accept on top of WAMR's
 * sock_open/sock_bind/... imports; the runtime checks every address against --addr-pool.
 * Build: clang --target=wasm32-wasi -O2 -I$WAMR/core/iwasm/libraries/lib-socket/inc \
 *          -o server.wasm server.c $WAMR/core/iwasm/libraries/lib-socket/src/wasi/wasi_socket_ext.c
 * Run:   iwasm --addr-pool=127.0.0.1/32 server.wasm 2 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wasi_socket_ext.h>

int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 1;
    const char *ip = argc > 2 ? argv[2] : "127.0.0.1";
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(8080)};
    inet_pton(AF_INET, ip, &a.sin_addr);
    if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 4)) {
        perror("socket/bind/listen"); return 1;
    }
    fprintf(stderr, "wasm server: listening on %s:8080\n", ip);
    for (int i = 0; i < n; i++) {
        int c = accept(s, NULL, NULL);
        if (c < 0) { perror("accept"); return 1; }
        char req[512]; ssize_t r = recv(c, req, sizeof req - 1, 0);
        req[r > 0 ? r : 0] = 0; req[strcspn(req, "\r\n")] = 0;
        fprintf(stderr, "wasm server: request %d: %s\n", i + 1, req);
        char body[64]; int bl = snprintf(body, sizeof body, "hello #%d from a wasm module\n", i + 1);
        char hdr[128]; int hl = snprintf(hdr, sizeof hdr,
            "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %d\r\n\r\n", bl);
        send(c, hdr, hl, 0); send(c, body, bl, 0); close(c);
    }
    close(s);
    return 0;
}
