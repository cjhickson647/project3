/* parser_demo.c: shows how a program finds its own role. 
Run: ./parser_demo config.txt 10.0.2.101 
*/
#include <stdio.h>
#include "config.h"

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s config.txt MY_REAL_IP\n", argv[0]); return 1; }
    struct config cfg;
    if (parse_config(argv[1], &cfg) != 0) return 1;
    print_config(&cfg);

    int r = find_router_by_real_ip(&cfg, argv[2]);
    int h = find_host_by_real_ip(&cfg, argv[2]);
    if (r >= 0)      printf("\nI am router %d\n", cfg.routers[r].id);
    else if (h >= 0) printf("\nI am host %d, overlay address %s\n", cfg.hosts[h].id, cfg.hosts[h].overlay_ip);
    else             printf("\n%s is not in the configuration\n", argv[2]);
    return 0;
}
