/* Lab 3 receiver: binds 127.0.0.102 and waits for one packet. */
#include "cs3516sock_patched.h"

int main(void) {
    /* TODO 1: create a socket bound to 127.0.0.102. */
    int sock = create_cs3516_socket_on("127.0.0.102");
    char buf[1100];
    /* TODO 2: wait for one packet with cs3516_recv and keep the number of bytes it returns. */
    int n = cs3516_recv(sock, buf, sizeof buf);
    (void)sock;
    printf("received %d bytes: %s\n", n, buf);
    return 0;
}
