/* tlsclient.c - a TLS client with OpenSSL: verify the server's certificate chain and name,
 * send a request, print the reply. Writes TLS secrets to $SSLKEYLOGFILE if it is set, so that
 * Wireshark can decrypt a capture of the session.
 * Usage: ./tlsclient HOST_IP PORT SERVER_NAME CA_FILE [1.2|1.3] */
#include <arpa/inet.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static FILE *keylog;
static void log_key(const SSL *ssl, const char *line) { (void)ssl; fprintf(keylog, "%s\n", line); fflush(keylog); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(int argc, char **argv)
{
	if (argc < 5) { fprintf(stderr, "usage: tlsclient HOST_IP PORT SERVER_NAME CA_FILE [1.2|1.3]\n"); return 2; }
	SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
	SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);		/* fail the handshake on a bad certificate */
	if (SSL_CTX_load_verify_locations(ctx, argv[4], NULL) != 1) { ERR_print_errors_fp(stderr); return 1; }
	if (argc > 5) {
		int v = !strcmp(argv[5], "1.2") ? TLS1_2_VERSION : TLS1_3_VERSION;
		SSL_CTX_set_min_proto_version(ctx, v);
		SSL_CTX_set_max_proto_version(ctx, v);
	}
	const char *kl = getenv("SSLKEYLOGFILE");
	if (kl && (keylog = fopen(kl, "a"))) SSL_CTX_set_keylog_callback(ctx, log_key);

	int s = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(atoi(argv[2])) };
	inet_pton(AF_INET, argv[1], &a.sin_addr);
	double t0 = now();
	if (connect(s, (struct sockaddr *)&a, sizeof a) < 0) { perror("connect"); return 1; }
	double t1 = now();

	SSL *ssl = SSL_new(ctx);
	SSL_set_fd(ssl, s);
	SSL_set_tlsext_host_name(ssl, argv[3]);		/* SNI: which site we want */
	SSL_set1_host(ssl, argv[3]);			/* the certificate must be for this name */
	if (SSL_connect(ssl) != 1) {
		long r = SSL_get_verify_result(ssl);
		fprintf(stderr, "handshake failed: %s\n", r != X509_V_OK ? X509_verify_cert_error_string(r) : "see below");
		ERR_print_errors_fp(stderr);
		return 1;
	}
	double t2 = now();
	X509 *cert = SSL_get1_peer_certificate(ssl);
	char subject[256], issuer[256];
	X509_NAME_oneline(X509_get_subject_name(cert), subject, sizeof subject);
	X509_NAME_oneline(X509_get_issuer_name(cert), issuer, sizeof issuer);
	printf("TCP connect %.1f ms, TLS handshake %.1f ms\n", (t1 - t0) * 1e3, (t2 - t1) * 1e3);
	printf("%s, cipher %s, group %s\n", SSL_get_version(ssl), SSL_get_cipher(ssl),
	       SSL_group_to_name(ssl, SSL_get_negotiated_group(ssl)));
	printf("server certificate: subject %s, issuer %s, verified\n", subject, issuer);

	char req[256];
	int n = snprintf(req, sizeof req, "GET / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n", argv[3]);
	SSL_write(ssl, req, n);
	char buf[4096];
	int r = SSL_read(ssl, buf, sizeof buf - 1);
	if (r > 0) { buf[r] = 0; printf("--- first %d bytes of the reply:\n%.*s\n", r, r > 200 ? 200 : r, buf); }
	SSL_shutdown(ssl);
	return 0;
}
