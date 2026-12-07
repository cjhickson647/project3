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
#include <stdbool.h>
#include <string.h>
#include <arpa/inet.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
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


// make the packet
int build_packet(unsigned char *buf, const char *src, const char *dst,
                 uint16_t ident, uint8_t ttl, uint16_t sport, uint16_t dport,
                 const void *payload, int plen) {

    if (plen < 0 || plen > MAXPAYLOAD)
        return -1;

    struct iphdr  *ip  = (struct iphdr *)buf;
    struct udphdr *udp = (struct udphdr *)(buf + sizeof(struct iphdr));
    memset(buf, 0, sizeof(struct iphdr) + sizeof(struct udphdr));  /* zero: tos, flags, offset, checksums */

    /* TODO 1: fill in the IPv4 header: version, ihl (header length in 32-bit words),
     *         tot_len (whole packet length), id (the ident), ttl, protocol (UDP is 17).
     *         saddr and daddr are already set for you below. */

    ip->version = 4;
    ip->ihl = 5;
    ip->tot_len = htons(sizeof(struct iphdr) + sizeof(struct udphdr) + plen);
    ip->id = htons(ident);
    ip->ttl = ttl;
    ip->protocol = 17;
    ip->saddr = inet_addr(src);   /* already network order */
    ip->daddr = inet_addr(dst);


    /* TODO 2: fill in the UDP header: source port, dest port, len (UDP header + payload). */
    udp->source = htons(sport);
    udp->dest = htons(dport);
    udp->len = htons(sizeof(struct udphdr) + plen);

    memcpy(buf + sizeof(struct iphdr) + sizeof(struct udphdr), payload, plen);
    return sizeof(struct iphdr) + sizeof(struct udphdr) + plen;
}

struct parsed_packet {
    struct iphdr ip;
    struct udphdr udp;
    const unsigned char *payload;
    int payload_len;
};

// unbuild the packet
static int parse_packet(const char *buf, int n,
                        struct parsed_packet *pkt) {
    if (!buf || !pkt || n < 28)
        return -1;

    // Copy IPv4 header
    memcpy(&pkt->ip, buf, sizeof(pkt->ip));

    if (pkt->ip.version != 4 ||
        pkt->ip.ihl != 5 ||
        pkt->ip.protocol != 17)
        return -1;

    memcpy(&pkt->udp, buf + sizeof(struct iphdr),
       sizeof(pkt->udp));

    int ip_len = ntohs(pkt->ip.tot_len);
    int udp_len = ntohs(pkt->udp.len);

    if (ip_len != n || udp_len != n - 20)
        return -1;

    pkt->payload = (const unsigned char *)buf + 28;
    pkt->payload_len = n - 28;

    return 0;
}

/* ---------- TODO 1: host sends a file ----------
 * Called once, before the loop, on a host that has send_config.txt.
 * Read send_config.txt, send the file size, then the file in 1,000-byte chunks. */

static void host_send_file(const struct config *cfg, int me, int sock) {
    //assume host WILL have send_config.txt
    FILE *config_in = fopen("send_config.txt", "rb");
    if (!config_in) { perror("send_config.txt"); return; }
    
    //hold send_config.txt info
    char *destOvIP = {0}; // setting it to 0 made compiler happy, lowk it prob needs to be defined differently
    char *srcP = {0};
    char *destOvUDP = {0};

    //read send_config.txt destination overlay IP, the source port, and then the destination port for the overlay UDP header
    if(fscanf(config_in, "%s %s %s", destOvIP, srcP, destOvUDP) == 0) {
        //if the file didn't open/all the info wasn't there
        perror("fscanf send_config.txt");
        return;
    }

    //close send_config.txt
    fclose(config_in);

    /*find the size of send_body.txt. Jump to the end with fseek, read the position with ftell, 
    then go back to the start with rewind. */
    //assume host WILL have send_body.txt
    FILE *in = fopen("send_body.txt", "rb");
    if (!in) { perror("send_body.txt"); return; }

    if (fseek(in, 0, SEEK_END) != 0) {
        perror("fseek");
        fclose(in);
        return;
    }

    //get the size of the body file
    char *size = (char *) ftell(in); //gulp


    //send size ALLEGEDLY
    // apparently you are supposed to traverse the graph to find the host's router
    // and that becomes the next ip
    int n = cs3516_send(sock, size, sizeof size, inet_addr("67"));

    rewind(in); //go back to file beginning


    // I think you are supposed to send the send_body and can probably get rid of most of this stuff

    //open "received" so that bytes are APPENDED and treated as binary.
    FILE *out = fopen("received", "ab");
    if (!out) { perror("received"); return; }

    unsigned char buf[MAXPAYLOAD];
    // size_t n;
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
// cfg = config file with graph of network
// me = ip of host
// buf = bytes from recv
// n = number of bytes from recv
static bool received_ids[65536] = {false};
static int highest_id = -1;
static int packet_count = 0;
static uint32_t file_size = 0;
static uint32_t received_bytes = 0;

static void host_handle_packet(const struct config *cfg, int me, char *buf, int n) {

    /* TODO 2: open "received" so that bytes are APPENDED and treated as binary.
     *         Which fopen mode does that? */

    struct parsed_packet pkt;

    if (parse_packet(buf, n, &pkt) != 0) {
        fprintf(stderr, "Invalid overlay packet\n");
        return;
    }

    uint16_t ident = ntohs(pkt.ip.id);

    // Validate file-size announcement before counting it
    if (ident == 0 && pkt.payload_len != 4)
        return;

    // Count every valid packet, including duplicates
    packet_count++;

    FILE *stats = fopen("received_stats.txt", "a");

    if (stats) {
        struct in_addr src = { .s_addr = pkt.ip.saddr };
        struct in_addr dst = { .s_addr = pkt.ip.daddr };

        char src_ip[INET_ADDRSTRLEN];
        char dst_ip[INET_ADDRSTRLEN];

        inet_ntop(AF_INET, &src, src_ip, sizeof(src_ip));
        inet_ntop(AF_INET, &dst, dst_ip, sizeof(dst_ip));

        fprintf(stats, "%s %s %u %u\n",
                src_ip,
                dst_ip,
                ntohs(pkt.udp.source),
                ntohs(pkt.udp.dest));

        fclose(stats);
    }

    // Don't process duplicate packets again
    if (received_ids[ident])
        return;

    received_ids[ident] = true;

    if (ident > highest_id) {
        highest_id = ident;
    }

    if (ident == 0) {
        // File-size announcement
        uint32_t network_size;
        memcpy(&network_size, pkt.payload, sizeof(network_size));

        file_size = ntohl(network_size);

        printf("File size: %u bytes\n", file_size);
        return;
    }

    // File-data packet
    FILE *out = fopen("received", "ab");
    if (!out) {
        perror("received");
        return;
    }

    size_t written = fwrite(pkt.payload, 1, pkt.payload_len, out);

    if (written != (size_t)pkt.payload_len) {
        perror("fwrite");
    }

    received_bytes += written;
    fclose(out);

    (void)cfg;
    (void)me;
    (void)buf;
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
    printf("File size: %u bytes\n", file_size);
    printf("Packets received: %d\n", packet_count);
    printf("Bytes received: %u\n", received_bytes);

    printf("Missing packet IDs:");

    for (int i = 0; i <= highest_id; i++) {
        if (!received_ids[i]) {
            printf(" %d", i);
        }
    }

    printf("\n");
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
