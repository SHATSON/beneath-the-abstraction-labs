#!/bin/sh
# sslsniff.sh - read TLS plaintext with uprobes on OpenSSL's SSL_write and SSL_read, while
# openssl s_client talks to openssl s_server over TLS 1.3 on localhost.
L=/lib/x86_64-linux-gnu/libssl.so.3
cd /tmp && openssl req -x509 -newkey rsa:2048 -nodes -keyout k.pem -out c.pem -days 1 -subj /CN=lab 2>/dev/null
ip link set lo up                                    # the lab guest's minimal init leaves lo down
echo "### symbols we will probe:"; bpftrace -l "uprobe:$L:SSL_*" | grep -E ":SSL_(write|read)$"
sleep 120 | openssl s_server -accept 127.0.0.1:4433 -key k.pem -cert c.pem -quiet > /tmp/server.out 2>&1 &   # stdin must stay open
S=$!
(sleep 20; printf 'GET /secret HTTP/1.1\r\nAuthorization: Bearer hunter2\r\n\r\n'; sleep 3) |
  openssl s_client -connect 127.0.0.1:4433 -quiet > /tmp/client.out 2>&1 &
timeout 45 bpftrace -e '
uprobe:'$L':SSL_write { printf("%-10s SSL_write %4d bytes: %s\n", comm, arg2, str(arg1, arg2)); }
uprobe:'$L':SSL_read  { @buf[tid] = arg1; }
uretprobe:'$L':SSL_read /@buf[tid] && (int32)retval > 0/ {
  printf("%-10s SSL_read  %4d bytes: %s\n", comm, (int32)retval, str(@buf[tid], (int32)retval));
  delete(@buf[tid]);
}
interval:s:35 { clear(@buf); exit(); }' 2>&1 | grep -v Attaching
echo "### the same bytes on the wire (tcpdump would show only TLS records), server received:"; cat /tmp/server.out; echo "### client output:"; head -5 /tmp/client.out
kill $S
