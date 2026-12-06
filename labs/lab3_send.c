/* Lab 3 sender. Run lab3_recv first, in another terminal.
 * Predict first: what happens if the sender runs before the receiver?
 * The addresses below are loopback addresses; the whole 127.0.0.0/8 range is this machine.
 */
#include "cs3516sock_patched.h"

int main(void) {
    /* TODO 1: create a socket bound to OUR address, 127.0.0.101,
     *         with create_cs3516_socket_on(...). */
    int sock = create_cs3516_socket_on("127.0.0.101");

    char msg[] = "HELLO";
    /* TODO 2: send msg to the next hop. Which address goes here: the overlay address or the
     *         real address of the machine that should receive it? cs3516_send takes the
     *         address as inet_addr("...") (see the comment at the top of the header). */
    int n = cs3516_send(sock, msg, sizeof msg, inet_addr("127.0.0.102"));
    (void)sock; (void)msg;

    printf("sent %d bytes\n", n);
    return 0;
}
