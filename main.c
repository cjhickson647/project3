/* main.c: starter for the overlay node (router or host). Single threaded.
 *
 * Run:  ./execname config.txt MY_REAL_IP
 *
 * main() is finished for you. It:
 *   1. reads the config,
 *   2. works out whether this program is a router or a host from MY_REAL_IP,
 *   3. binds one UDP socket to that address,
 *   4. runs one poll() loop that hands each arriving packet to your code.
 *
 * You fill in the four functions marked TODO. Search for "TODO" to find them.
 */
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <poll.h>
#include <unistd.h>
#include "config.h"
#include "cs3516sock_patched.h"

#define BUF_SIZE 1100          /* the largest overlay packet is 1,028 bytes */
#define POLL_MS  1000          /* wake up every second so we never block forever */
#define MAXPAYLOAD 1000        //max bytes to be read/sent at once

static volatile sig_atomic_t stop = 0;
static void on_sigint(int s) { 
     (void)s; 
     stop = 1; 
}

/* ---------- TODO 1: host sends a file ----------
 * Called once, before the loop, on a host that has send_config.txt.
 * Read send_config.txt, send the file size, then the file in 1,000-byte chunks. */

static void host_send_file(const struct config *cfg, int me, int sock) {
    //assume host WILL have send_config.txt
    FILE *in = fopen("send_config.txt", "rb");
    if (!in) { perror("send_config.txt"); return 1; }
    
    //hold send_config.txt info
    char destOvIP*;
    char srcP*;
    char destOvUDP*;

    //read send_config.txt destination overlay IP, the source port, and then the destination port for the overlay UDP header
    if(fscanf(in, "%s %s %s", &destOvIP, &srcP, &destOvUDP) = 0) {
        //if the file didn't open/all the info wasn't there
        perror("fscanf send_config.txt");
        return 1;
    }

    //close send_config.txt
    fclose(in);

    /*find the size of send_body.txt. Jump to the end with fseek, read the position with ftell, 
    then go back to the start with rewind. */
    //assume host WILL have send_body.txt
    FILE *in = fopen("send_body.txt", "rb");
    if (!in) { perror("send_body.txt"); return 1; }

    if (fseek(in, 0, SEEK_END) != 0) {
        perror("fseek");
        fclose(in);
        return 1;
    }

    //get the size of the body file
    char size* = (char *) ftell(in); //gulp


    //send size ALLEGEDLY
    int n = cs3516_send(sock, size, (int *) size, sizeof size, /*idk where it goes...*/);

    rewind(in); //go back to file beginning

    //open "received" so that bytes are APPENDED and treated as binary.
    FILE *out = fopen("received", "ab");
    if (!out) { perror("received"); return 1; }

    unsigned char buf[MAXPAYLOAD];
    size_t n;
    int packets = 0;
    /* TODO 3: loop: read up to MAXPAYLOAD bytes with fread (what does it return?),
     *         write exactly the bytes you read to out with fwrite, count the packet.
     *         Stop when fread returns 0. */

    while((n = fread(buf, 1, MAXPAYLOAD, in)) > 0) {
        if(fwrite(buf, n, MAXPAYLOAD, out) != 0) {
            packets++;
        }
    }

    (void)cfg; 
    (void)me; 
    (void)sock;
}

/* ---------- TODO 2 : host receives a packet ----------
 * Called for every packet that arrives at a host. Append the data to "received".
 * Keep the counts you need for received_stats.txt. */
static void host_handle_packet(const struct config *cfg, int me, char *buf, int n) {
    (void)cfg; 
    (void)me;
    (void)buf;
    printf("host_handle_packet: TODO (got %d bytes)\n", n);
}

/* ---------- TODO 3 : router forwards a packet ----------
 * Called for every packet that arrives at a router. Steps, in order:
 *   subtract 1 from the TTL; if it is 0, log TTL_EXPIRED and stop;
 *   look up the destination; if there is no match, log NO_ROUTE_TO_HOST and stop;
 *   otherwise log SENT_OKAY with the next hop and send it. */
static void router_handle_packet(const struct config *cfg, int me, int sock, char *buf, int n) {
    (void)cfg; 
    (void)me; 
    (void)sock; 
    (void)buf;
    printf("router_handle_packet: TODO (got %d bytes)\n", n);
}

/* ---------- TODO 4: write received_stats.txt ----------
 * Called once when the program stops (press Ctrl-C). Hosts only. */
static void host_finish(const struct config *cfg, int me) {
    (void)cfg; 
    (void)me;
    printf("host_finish: TODO\n");
}

int main(int argc, char **argv) {
    if (argc != 3) { 
        fprintf(stderr, "usage: %s config.txt MY_REAL_IP\n", argv[0]); 
        return 1; 
    }

    struct config cfg;
    if (parse_config(argv[1], &cfg) != 0)
        return 1;

    int r = find_router_by_real_ip(&cfg, argv[2]);
    int h = find_host_by_real_ip(&cfg, argv[2]);
    if (r < 0 && h < 0) { 
         fprintf(stderr, "%s is not in the configuration\n", argv[2]); 
         return 1; 
     }
    
    int is_router = (r >= 0);
    int me = is_router ? r : h;
    printf("I am %s %d (%s)\n", is_router ? "router" : "host",
           is_router ? cfg.routers[r].id : cfg.hosts[h].id, argv[2]);

    int sock = create_cs3516_socket_on(argv[2]);
    signal(SIGINT, on_sigint);

    if (!is_router && access("send_config.txt", F_OK) == 0)
        host_send_file(&cfg, me, sock);

    char buf[BUF_SIZE];
    struct pollfd p = { .fd = sock, .events = POLLIN, .revents = 0 };
    while (!stop) {
        int ready = poll(&p, 1, POLL_MS);
        if (ready > 0 && (p.revents & POLLIN)) {
            int n = cs3516_recv(sock, buf, sizeof buf);
            if (n < 0) { perror("recv"); continue; }
            if (is_router) 
                 router_handle_packet(&cfg, me, sock, buf, n);
            else           
                 host_handle_packet(&cfg, me, buf, n);
        }
    }

    if (!is_router) host_finish(&cfg, me);
    close(sock);
    return 0;
}
