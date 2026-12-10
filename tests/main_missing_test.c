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
#include <stdlib.h> //for atoi
#include <time.h>

#define BUF_SIZE 1100          /* the largest overlay packet is 1,028 bytes */
#define POLL_MS  1000          /* wake up every second so we never block forever */
#define MAXPAYLOAD 1000        //max bytes to be read/sent at once

static volatile sig_atomic_t stop = 0;
static void on_sigint(int s) { 
     (void)s; 
     stop = 1; 
}


// make the packet
int build_packet(unsigned char *buf, const char *src, const char *dst, uint16_t ident, uint8_t ttl, uint16_t sport, uint16_t dport, const void *payload, int plen) {
    if (plen < 0 || plen > MAXPAYLOAD){ 
        return -1;                           
    }

    struct iphdr  *ip  = (struct iphdr *)buf;
    struct udphdr *udp = (struct udphdr *)(buf + sizeof(struct iphdr));
    memset(buf, 0, sizeof(struct iphdr) + sizeof(struct udphdr));  /* zero: tos, flags, offset, checksums */

    /* fill in the IPv4 header: version, ihl (header length in 32-bit words),
     * tot_len (whole packet length), id (the ident), ttl, protocol (UDP is 17).
     * saddr and daddr are already set for you below. */

    ip->version = 4;
    ip->ihl = 5;
    ip->tot_len = htons(sizeof(struct iphdr) + sizeof(struct udphdr) + plen);
    ip->id = htons(ident);
    ip->ttl = ttl;
    ip->protocol = 17;
    ip->saddr = inet_addr(src);   /* already network order */
    ip->daddr = inet_addr(dst);


    //fill in the UDP header: source port, dest port, len (UDP header + payload). */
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

/* --------- DONE 1: host sends a file ----------
 * Called once, before the loop, on a host that has send_config.txt.
 * Read send_config.txt, send the file size, then the file in 1,000-byte chunks. */

static void host_send_file(const struct config *cfg, int me, int sock) {
    //assume host WILL have send_config.txt
    FILE *config_in = fopen("send_config.txt", "rb");
    //if not error
    if (!config_in) { perror("send_config.txt"); return; }
    
    //hold send_config.txt info
    char destOvIP[32] = "";
    char srcP[32] = "";
    char destOvUDP[32] = "";

    //read send_config.txt destination overlay IP, the source port, and then the destination port for the overlay UDP header
    if(fscanf(config_in, "%s %s %s", destOvIP, srcP, destOvUDP) != 3) {
        //if the file didn't open/all the info wasn't there
        perror("fscanf send_config.txt");
        fclose(config_in);
        return;
    }

    //close send_config.txt
    fclose(config_in);

    //assume host WILL have send_body.txt
    FILE *body_file = fopen("send_body", "rb");
    //if not error
    if (!body_file) { perror("send_body"); return; }

    //get the end of the file
    if (fseek(body_file, 0, SEEK_END) != 0) {
        perror("fseek");
        fclose(body_file);
        return;
    }

    //get the size of the body file
    long size = ftell(body_file);
    //then change to network byte order for later! (with htonl)
    uint32_t net_size = htonl((uint32_t)size);

    //go back to file beginning
    rewind(body_file);

    //Create some packet header variables from what we alr know/have
    const char *my_overlay_ip = cfg->hosts[me].overlay_ip; //find overlay ip
    uint16_t ident = 0; //assign the identification field as 0 so the reciever knows its the "size" packet
    unsigned char pkt[MAXPAYLOAD + 100]; //room for header and payload

    //Find this hosts router using the hlinks array
    int my_id = cfg->hosts[me].id; //get the current hosts actual id
    int my_router = -1; //where we will save this hosts corresponding router (-1 = "none")

    //Search through the host-router links to find our corresponding router
    for(int i = 0; i < cfg->n_hlinks; i++){ //for each link...
        if (cfg->hlinks[i].host_id == my_id){ //if a link with my_id is found...
            my_router = find_router_by_id(cfg, cfg->hlinks[i].router_id);
            break; //exit loop early bc we found the router
        }
    }

    //If we couldn't find a matching router (edge case)
    if (my_router == -1){
        perror("no corresponding router");
        fclose(body_file);
        return;
    }

    //convert the router from a string to an unsigned 32 bit int
    uint32_t next_hop = inet_addr(cfg->routers[my_router].real_ip);

    //make the size packet!!!
    int n = build_packet(pkt, //buffer being filled with the header we're making
                         my_overlay_ip, //the curr hosts IP
                         destOvIP, //the dest hosts IP
                         ident, //packet type ("size" packet in this case)
    /*       :-3      */ cfg->default_ttl, //give the packet the given cfg's ttl (should alr be assigned)
                         atoi(srcP), //source port
                         atoi(destOvUDP), //dest overlay UDP
                         &net_size, //payload (in this case, just the size!)
                         sizeof(net_size)); //payload size

    //Send packet!!!, throw error if failed
    if (n < 0 || cs3516_send(sock,(char *) pkt, n, next_hop) < 0) {
    fprintf(stderr, "failed to send size packet\n");
    fclose(body_file);
    return;
    }

    //increment the packet num identifier bc we just sent a packet (duh)
    ident++;

    //make buffer to hold file contents as we read them
    unsigned char buf[MAXPAYLOAD];

    //read the body file!!
    while((n = fread(buf, 1, MAXPAYLOAD, body_file)) > 0){ //while the body file has content to read...


        // Test only: simulate losing packet ID 2
        if (ident == 2) {
            ident++;
            continue;
        }

    
        //build + send packet
        int next_packet = build_packet(pkt, my_overlay_ip, destOvIP, ident, cfg->default_ttl, atoi(srcP), atoi(destOvUDP), buf, n);

        //Send packet, throw error if failed
        if( next_packet < 0 || cs3516_send(sock,(char *) pkt, next_packet, next_hop) < 0){
            perror("failed to send body packet");
            break;
        }

        //increment packets sent
        ident++;

        //Add a 1ms pause between sending packets, added to help reduce packet loss while sending large files
        usleep(1000);
    }

    //Print out sent file info
    printf("Sent file: %ld bytes, %u packets\n", size, (unsigned)ident);

    //close body file
    fclose(body_file);

    //silence warnings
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
    /* open "received" so that bytes are APPENDED and treated as binary.
     * Which fopen mode does that? */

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
 *   1) subtract 1 from the TTL; if it is 0, log TTL_EXPIRED and stop;
 *   2) look up the destination; if there is no match, log NO_ROUTE_TO_HOST and stop;
 *   3) otherwise log SENT_OKAY with the next hop and send it. */
static void router_handle_packet(const struct config *cfg, int me, int sock, char *buf, int n) {
    struct parsed_packet pkt; //temp copy so we can read header
    //make sure the packets recieved is in the correct format, as well as log the IP and UDP headers
    if (parse_packet(buf, n, &pkt) != 0) {
        fprintf(stderr, "Invalid overlay packet\n");
        return;
    }

    struct iphdr *ip = (struct iphdr *)buf; //read the first 20 bytes to retrieve the IP header, hold ACTUAL buffer not copy
    uint16_t ident = ntohs(ip->id); //convert back to host-byte order

    const char *next_ip = NULL; //real IP of the next hop
    //vars being converted to text format to be printed to log later
    char src_ip[INET_ADDRSTRLEN], dst_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &ip->saddr, src_ip, sizeof src_ip);
    inet_ntop(AF_INET, &ip->daddr, dst_ip, sizeof dst_ip);

    //Subtract 1 from the ttl if it isn't currently 1 (will become 0!!)
    if (ip->ttl > 1) {//if ttl wont expire...
        ip->ttl--;
    } else { //if ttle expired...
        //Open the log file
        FILE *logf = fopen("ROUTER_control.txt", "a");
        //log the ttl expiration in the log file
        if (logf){ //if the file opened...
            fprintf(logf, "%ld %s %s %u TTL_EXPIRED\n", (long)time(NULL), src_ip, dst_ip, (unsigned)ident); 
            fclose(logf); 
        }
        return;
    }

    uint32_t dest = ntohl(ip->daddr); //prefix_net is host order

    //vars to hold the host with the best-matching prefix
    int best = -1;
    int best_len = -1;

    //using a mask, find the best prefix matching
    for (int i = 0; i < cfg->n_hlinks; i++) { //for every host in cfg...
        //note the length of the current prefix...
        int len = cfg->hlinks[i].prefix_len;
        //create the prefix mask for comparison
        uint32_t mask = (len == 0) ? 0 : (0xFFFFFFFFu << (32 - len));
        if ((dest & mask) == (cfg->hlinks[i].prefix_net & mask) && len > best_len) { //if the current prefix matches AND is longer than the old best...
            //make the current host the new best
            best = i;
            best_len = len;
        }
    }

    if (best >= 0) {//if a match was found...
        if (cfg->hlinks[best].router_id == cfg->routers[me].id) { //if the next IP is connected to THIS router...
            //get the best next hosts id
            int h = find_host_by_id(cfg, cfg->hlinks[best].host_id);
            if (h >= 0){//if an id was found...
                //log the next hop's IP
                next_ip = cfg->hosts[h].real_ip;
            } else {
                //Open the log file
                FILE *logf = fopen("ROUTER_control.txt", "a");
                //log that there was no route to the host
                if (logf){ //if the file opened...
                    fprintf(logf, "%ld %s %s %u NO_ROUTE_TO_HOST\n", (long)time(NULL), src_ip, dst_ip, (unsigned)ident); 
                    fclose(logf); 
                }
                return;
            }
        } else { //if the next destination belongs to a DIFFERENT router...
            //get the best next router's id
            int r = find_router_by_id(cfg, cfg->hlinks[best].router_id);
            if (r >= 0){ //if an id was found...
                //log the next hop's IP
                next_ip = cfg->routers[r].real_ip;
            } else {
                //Open the log file
                FILE *logf = fopen("ROUTER_control.txt", "a");
                //log that there was no route to the router
                if (logf){ //if the file opened...
                    fprintf(logf, "%ld %s %s %u NO_ROUTE_TO_HOST\n", (long)time(NULL), src_ip, dst_ip, (unsigned)ident); 
                    fclose(logf); 
                }
                return;
            }
        }
    } else { //if a prefix match wasn't found...
        //Open the log file
        FILE *logf = fopen("ROUTER_control.txt", "a");
        //log that there was no route to the router
        if (logf){ //if the file opened...
            fprintf(logf, "%ld %s %s %u NO_ROUTE_TO_HOST\n", (long)time(NULL), src_ip, dst_ip, (unsigned)ident); 
            fclose(logf); 
        }
        return;
    }

    //send the packet to the next hop, catch if failed
    if (cs3516_send(sock, buf, n, inet_addr(next_ip)) < 0) {
        perror("SEND FAILED");
        return;
    }

    //Open the log file
    FILE *logf = fopen("ROUTER_control.txt", "a");
    //log that the packet was successfully sent
    if (logf) { //if the file opened...
        fprintf(logf, "%ld %s %s %u SENT_OKAY %s\n", (long)time(NULL), src_ip, dst_ip, (unsigned)ident, next_ip); 
        fclose(logf);
    }

    //silence warnings
    (void)cfg; 
    (void)me; 
    (void)sock; 
    (void)buf;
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
