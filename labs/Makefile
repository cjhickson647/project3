CC = gcc
CFLAGS = -Wall -Wextra -g
LABS = lab1_files lab2_header lab3_send lab3_recv lab4_route

all: $(LABS)

%: %.c cs3516sock_patched.h
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(LABS) received ROUTER_control.txt
