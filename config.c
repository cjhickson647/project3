/* config.c: starter parser. Just use it -- no need to edit it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include "config.h"

static int copy_ip(char *dst, const char *src) {
    struct in_addr tmp;
    if (strlen(src) >= IP_LEN || inet_pton(AF_INET, src, &tmp) != 1) return -1;
    strcpy(dst, src);
    return 0;
}

/* "1.2.3.0/24" -> prefix (host order) and length. Returns 0 or -1. */
static int parse_prefix(const char *text, struct hlink *h) {
    char buf[24];
    if (strlen(text) >= sizeof buf) return -1;
    strcpy(buf, text);
    char *slash = strchr(buf, '/');
    if (!slash) return -1;
    *slash = '\0';
    char *end;
    long len = strtol(slash + 1, &end, 10);
    if (*end != '\0' || len < 0 || len > 32) return -1;
    struct in_addr a;
    if (inet_pton(AF_INET, buf, &a) != 1) return -1;
    h->prefix_net = ntohl(a.s_addr);
    h->prefix_len = (int)len;
    strcpy(h->prefix_text, text);
    return 0;
}

int parse_config(const char *path, struct config *c) {
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return -1; }
    memset(c, 0, sizeof *c);

    char line[256];
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        int type;
        if (line[0] == '\n' || line[0] == '#') continue;      /* skip blank lines and comments */
        if (sscanf(line, "%d", &type) != 1) goto bad;

        if (type == 0) {
            if (sscanf(line, "%d %d %d", &type, &c->queue_length, &c->default_ttl) != 3) goto bad;
        } else if (type == 1) {
            struct router *r = &c->routers[c->n_routers];
            char ip[64];
            if (c->n_routers >= MAX_NODES || sscanf(line, "%d %d %63s", &type, &r->id, ip) != 3 || copy_ip(r->real_ip, ip)) goto bad;
            c->n_routers++;
        } else if (type == 2) {
            struct host *h = &c->hosts[c->n_hosts];
            char rip[64], oip[64];
            if (c->n_hosts >= MAX_NODES || sscanf(line, "%d %d %63s %63s", &type, &h->id, rip, oip) != 4
                || copy_ip(h->real_ip, rip) || copy_ip(h->overlay_ip, oip)) goto bad;
            c->n_hosts++;
        } else if (type == 3) {
            struct rlink *l = &c->rlinks[c->n_rlinks];
            if (c->n_rlinks >= MAX_LINKS || sscanf(line, "%d %d %d %d %d", &type, &l->r1, &l->delay1, &l->r2, &l->delay2) != 5) goto bad;
            c->n_rlinks++;
        } else if (type == 4) {
            struct hlink *h = &c->hlinks[c->n_hlinks];
            char prefix[64];
            if (c->n_hlinks >= MAX_LINKS ||
                sscanf(line, "%d %d %d %63s %d %d", &type, &h->router_id, &h->router_delay, prefix, &h->host_id, &h->host_delay) != 6
                || parse_prefix(prefix, h)) goto bad;
            c->n_hlinks++;
        } else goto bad;
        continue;
    bad:
        fprintf(stderr, "%s:%d: cannot read this line: %s", path, lineno, line);
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

int find_router_by_real_ip(const struct config *c, const char *ip) {
    for (int i = 0; i < c->n_routers; i++) if (strcmp(c->routers[i].real_ip, ip) == 0) return i;
    return -1;
}
int find_host_by_real_ip(const struct config *c, const char *ip) {
    for (int i = 0; i < c->n_hosts; i++) if (strcmp(c->hosts[i].real_ip, ip) == 0) return i;
    return -1;
}
int find_host_by_id(const struct config *c, int id) {
    for (int i = 0; i < c->n_hosts; i++) if (c->hosts[i].id == id) return i;
    return -1;
}
int find_router_by_id(const struct config *c, int id) {
    for (int i = 0; i < c->n_routers; i++) if (c->routers[i].id == id) return i;
    return -1;
}

void print_config(const struct config *c) {
    printf("queue_length %d (ignored), default_ttl %d\n", c->queue_length, c->default_ttl);
    for (int i = 0; i < c->n_routers; i++) printf("router %d  real %s\n", c->routers[i].id, c->routers[i].real_ip);
    for (int i = 0; i < c->n_hosts; i++)
        printf("host %d  real %s  overlay %s\n", c->hosts[i].id, c->hosts[i].real_ip, c->hosts[i].overlay_ip);
    for (int i = 0; i < c->n_rlinks; i++) printf("router link %d <-> %d\n", c->rlinks[i].r1, c->rlinks[i].r2);
    for (int i = 0; i < c->n_hlinks; i++) {
        int hi = find_host_by_id(c, c->hlinks[i].host_id);
        printf("prefix %s via router %d -> host %d (%s)\n", c->hlinks[i].prefix_text, c->hlinks[i].router_id,
               c->hlinks[i].host_id, hi >= 0 ? c->hosts[hi].real_ip : "?");
    }
}
