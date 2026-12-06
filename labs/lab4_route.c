/* Lab 4: longest-prefix match by linear scan, plus one log line per lookup.
 * Predict first, for the table below: where do 10.2.5.9, 10.2.9.1, 10.7.0.1 and 11.0.0.1 go?
 * All addresses here are in HOST byte order (that is what ntohl(inet_addr(...)) gives you).
 */
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <arpa/inet.h>

struct entry { uint32_t prefix; int len; const char *next; };

int match(uint32_t ip, uint32_t prefix, int len) {
    if (len == 0) return 1;                  /* shifting a 32-bit value by 32 is undefined */
    /* TODO 1: build a mask with the top 'len' bits set to 1 and the rest 0.
     *         Hint: start from 0xFFFFFFFF and shift left by (32 - len). */
    uint32_t mask = 0xFFFFFFFFu << (32 - len);
    /* TODO 2: return 1 if ip and prefix agree on the bits the mask keeps, else 0. */
    return (ip & mask) == (prefix & mask);
    (void)ip; (void)prefix; (void)mask;
}

const struct entry *lookup(const struct entry *t, int n, uint32_t ip) {
    const struct entry *best = NULL;
    for (int i = 0; i < n; i++) {
        if(match(ip, t[i].prefix, t[i].len) && (!best || t[i].len > best->len)) {
            best = &t[i];
        }
        /* TODO 3: if entry i matches ip AND is longer than the best so far (or there is no
         *         best yet), remember it. */
        (void)t; (void)ip;
    }
    return best;
}

int main(void) {
    struct entry table[] = {
        { ntohl(inet_addr("10.0.0.0")), 8,  "router 2" },
        { ntohl(inet_addr("10.2.0.0")), 16, "router 3" },
        { ntohl(inet_addr("10.2.5.0")), 24, "host 3"   },
    };
    const char *tests[] = { "10.2.5.9", "10.2.9.1", "10.7.0.1", "11.0.0.1" };
    FILE *log = fopen("ROUTER_control.txt", "a");
    for (int i = 0; i < 4; i++) {
        const struct entry *e = lookup(table, 3, ntohl(inet_addr(tests[i])));
        if (e) {
            printf("%s -> %s\n", tests[i], e->next);
            fprintf(log, "%ld 1.2.3.1 %s 0 SENT_OKAY %s\n", (long)time(NULL), tests[i], e->next);
        } else {
            printf("%s -> no route\n", tests[i]);
            fprintf(log, "%ld 1.2.3.1 %s 0 NO_ROUTE_TO_HOST\n", (long)time(NULL), tests[i]);
        }
        /* TODO 4: if e is not NULL, print "<test> -> <next>" and append a log line:
         *           UNIXTIME 1.2.3.1 <test> 0 SENT_OKAY <next>
         *         otherwise print "<test> -> no route" and append:
         *           UNIXTIME 1.2.3.1 <test> 0 NO_ROUTE_TO_HOST
         *         time(NULL) gives UNIXTIME. */
        (void)e; (void)log; (void)tests;
    }
    fclose(log);
    return 0;
}
