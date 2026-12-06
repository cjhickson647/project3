/* config.h: starter parser for the overlay configuration file 
 * Line types:
 *   0 QUEUE_LENGTH DEFAULT_TTL
 *   1 ROUTER_ID REAL_IP
 *   2 HOST_ID REAL_IP OVERLAY_IP
 *   3 ROUTER_1_ID DELAY_1 ROUTER_2_ID DELAY_2
 *   4 ROUTER_ID ROUTER_DELAY OVERLAY_PREFIX HOST_ID HOST_DELAY
 *
 * All delay fields and queue_length are stored but this term's project ignores them.
 * IP addresses are kept as text. prefix_net is the prefix as a number in HOST byte order.
 */
#ifndef CONFIG_H
#define CONFIG_H
#include <stdint.h>

#define MAX_NODES 64
#define MAX_LINKS 256
#define IP_LEN 16          /* "255.255.255.255" plus the terminating zero */

struct router { int id; char real_ip[IP_LEN]; };
struct host   { int id; char real_ip[IP_LEN]; char overlay_ip[IP_LEN]; };
struct rlink  { int r1, delay1, r2, delay2; };                 /* type 3 */
struct hlink  {                                                /* type 4 */
    int router_id, router_delay;
    uint32_t prefix_net;     /* prefix, host byte order (e.g. 1.2.3.0 = 0x01020300) */
    int prefix_len;          /* the number after the slash */
    char prefix_text[24];    /* "1.2.3.0/24", for printing */
    int host_id, host_delay;
};

struct config {
    int queue_length, default_ttl;                              /* type 0 */
    struct router routers[MAX_NODES]; int n_routers;
    struct host   hosts[MAX_NODES];   int n_hosts;
    struct rlink  rlinks[MAX_LINKS];  int n_rlinks;
    struct hlink  hlinks[MAX_LINKS];  int n_hlinks;
};

/* Read the file at path. Returns 0 on success, -1 on error (a message is printed). */
int parse_config(const char *path, struct config *c);

/* Find a router or host by its real IP. Return the array index, or -1 if absent. */
int find_router_by_real_ip(const struct config *c, const char *ip);
int find_host_by_real_ip(const struct config *c, const char *ip);

/* Find a host by its id. Return the array index, or -1 if absent. */
int find_host_by_id(const struct config *c, int id);
int find_router_by_id(const struct config *c, int id);

/* Print everything that was read (for testing). */
void print_config(const struct config *c);
#endif
