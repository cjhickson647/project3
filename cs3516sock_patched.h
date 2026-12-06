/* cs3516sock_patched.h
 * Same interface as the original cs3516sock.h, with two changes:
 *   1. create_cs3516_socket_on(ip) binds to ONE address (for example 127.0.0.101),
 *      so several nodes can share MYPORT on one machine. Pass the node's own real IP
 *      from the config file. create_cs3516_socket() still exists and binds to all
 *      addresses, as in the original.
 *   2. It no longer calls an undeclared error(), so it compiles on newer gcc.
 * cs3516_send() takes nextIP as a raw network-order address, as inet_addr() returns.
 * Define MYPORT before including this header to use a different port.
 */
#ifndef CS3516SOCK_PATCHED_H
#define CS3516SOCK_PATCHED_H
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifndef MYPORT
#define MYPORT 5950   /* Every node uses this one port. On a shared server, pick a number no other team uses. */
#endif

static inline void cs3516_fail(const char *msg) { perror(msg); exit(1); }

/* Bind to one local address, e.g. "127.0.0.101". Pass NULL to bind to all addresses. */
static inline int create_cs3516_socket_on(const char *bind_ip) {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) cs3516_fail("Error creating CS3516 socket");
    struct sockaddr_in server;
    memset(&server, 0, sizeof server);
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = bind_ip ? inet_addr(bind_ip) : htonl(INADDR_ANY);
    server.sin_port = htons(MYPORT);
    if (bind(sock, (struct sockaddr *)&server, sizeof server) < 0) cs3516_fail("Unable to bind CS3516 socket");
    return sock;
}

/* Original behavior: bind to all addresses. Only one node per machine can use this. */
static inline int create_cs3516_socket(void) { return create_cs3516_socket_on(NULL); }

/* Blocks until a packet arrives. Returns the number of bytes received. */
static inline int cs3516_recv(int sock, char *buffer, int buff_size) {
    struct sockaddr_in from;
    socklen_t fromlen = sizeof from;
    return (int)recvfrom(sock, buffer, buff_size, 0, (struct sockaddr *)&from, &fromlen);
}

/* nextIP: next hop's real IPv4 address in network byte order (the value inet_addr returns). */
static inline int cs3516_send(int sock, char *buffer, int buff_size, unsigned long nextIP) {
    struct sockaddr_in to;
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET;
    to.sin_port = htons(MYPORT);
    to.sin_addr.s_addr = (in_addr_t)nextIP;
    return (int)sendto(sock, buffer, buff_size, 0, (struct sockaddr *)&to, sizeof to);
}
#endif
