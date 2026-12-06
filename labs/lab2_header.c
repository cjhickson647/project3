/* Lab 2: build the overlay IPv4 + UDP header and print it in hex.
 * Target (the packet from the Written Review practice question):
 *   0000  45 00 00 21 00 03 00 00
 *   0008  3e 11 00 00 0a 02 00 02
 *   0010  0a 01 00 02 13 88 17 70
 *   0018  00 0d 00 00 48 45 4c 4c
 *   0020  4f
 * Predict first: write the first 8 bytes by hand before you run anything.
 * Remember: multi-byte fields go out in NETWORK byte order (htons / htonl).
 * Man pages: man 3 htons, man 3 inet_addr; fields: grep -A20 "struct iphdr" /usr/include/netinet/ip.h
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>
#include <netinet/ip.h>
#include <netinet/udp.h>

int build_packet(unsigned char *buf, const char *src, const char *dst,
                 uint16_t ident, uint8_t ttl, uint16_t sport, uint16_t dport,
                 const char *payload, int plen) {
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
    (void)ident; (void)ttl; (void)sport; (void)dport; (void)udp;
}

int main(void) {
    unsigned char pkt[1028];
    int len = build_packet(pkt, "10.2.0.2", "10.1.0.2", 3, 62, 5000, 6000, "HELLO", 5);
    for (int i = 0; i < len; i++) {
        if (i % 8 == 0) printf("\n%04x ", i);
        printf(" %02x", pkt[i]);
    }
    printf("\n");
    return 0;
}
