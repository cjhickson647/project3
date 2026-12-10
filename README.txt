CS3516 Project 3 - Overlay Network

1. BUILD AND RUN

This project implements an overlay network using UDP sockets. A single executable operates 
as either a router or an end host, depending on the real IP address provided at startup.

Building:

From the project directory, run:

    make all

To remove compiled files:

    make clean

Running:

Each node runs as a separate instance of the same executable. All nodes use the same configuration file, 
but each has its own working directory for input and output files. The following examples assume each terminal
starts in the project root. Run each node in a separate terminal, starting routers and receivers
before senders.

For example, to start Router 1 from its working directory:

    cd run/router1
    ../../overlay ../../config.txt 127.0.0.101

To start Host 4:

    cd run/host4
    ../../overlay ../../config.txt 127.0.0.104

The configuration file determines which nodes are routers, which are hosts, and how they are connected.

A host with send_config.txt in its working directory operates as a sender. This file contains the destination 
overlay IP address, source UDP port, and destination UDP port, separated by spaces. The sender reads the binary
file send_body and transmits its contents.

A host without send_config.txt operates as a receiver. Incoming file data is appended to received, while packet
information is recorded in received_stats.txt.

Routers forward packets based on the destination overlay IP address and record their forwarding decisions in ROUTER_control.txt.

Press Ctrl+C to terminate a running node.


2. TEST PLAN

Test 1: Basic File Transfer
Configuration: Host 4 (1.2.3.1) sends to Host 5 (4.5.6.1).
Expected: Host 5 receives the file successfully. The contents of received should match send_body exactly.
Verification: Run cmp on the original and received files.
Result: PASS - Host 5 received 45 bytes across 2 packets. The cmp command confirmed that received and send_body were identical.

Test 2: TTL Expiration
Configuration: Set the default TTL to 1 and send a packet from Host 4 to Host 5.
Expected: Router 1 decrements the TTL to 0, drops the packet, and records TTL_EXPIRED in ROUTER_control.txt. Host 5 does not receive the packet.
Result: PASS - Router 1 correctly dropped both packets when TTL reached zero. TTL_EXPIRED logged to ROUTER_control.txt.
Expected log:
UNIXTIME 1.2.3.1 4.5.6.1 0 TTL_EXPIRED
UNIXTIME 1.2.3.1 4.5.6.1 1 TTL_EXPIRED

Test 3: No Matching Route
Configuration: Send a packet to an overlay destination that does not match any configured prefix, such as 9.9.9.9.
Expected: Router 1 drops the packet and records NO_ROUTE_TO_HOST in ROUTER_control.txt.
Result: PASS - Router 1 correctly identified the unreachable destination and logs to ROUTER_control.txt
Expected log:
UNIXTIME 1.2.3.1 9.9.9.9 0 NO_ROUTE_TO_HOST
UNIXTIME 1.2.3.1 9.9.9.9 1 NO_ROUTE_TO_HOST

Test 4: Longest-Prefix Matching
Configuration: Add an overlapping prefix to the configuration file and send a packet matching both prefixes.
Expected: The router chooses the route with the longest matching prefix and records SENT_OKAY with the correct next hop.
Result: PASS - Router 1 selected the more specific 4.5.6.0/25 prefix over 4.5.6.0/24. Both packets were 
forwarded to Router 3 (127.0.0.103), as confirmed by SENT_OKAY entries in ROUTER_control.txt.
Expected log:
UNIXTIME 1.2.3.1 4.5.6.1 0 SENT_OKAY 127.0.0.103
UNIXTIME 1.2.3.1 4.5.6.1 1 SENT_OKAY 127.0.0.103

Test 5: Missing Packet Detection
Configuration: Deliver packets with identification numbers 0, 1, 3, and 4, omitting packet 2.
Expected: The receiving host reports packet 2 as missing when terminated.
Result: PASS - A 3500-byte file was transmitted with packet ID 2 intentionally omitted. Host 5 received 4 packets
totaling 2500 data bytes and correctly reported packet ID 2 as missing.

Test 6: Binary File Transfer
Configuration: Use a send_body file containing arbitrary binary data.
Expected: The received file matches the original byte-for-byte.
Result: PASS - Successfully transferred a 2048-byte binary file in 4 packets (1 size announcement and 3 data packets).
The cmp command confirmed that the files were identical.

Test 7: Wireshark Verification
Configuration: Capture overlay packets on the loopback interface during a Host 4 to Host 5 transfer.
Expected: The same packet appears at successive hops with identical overlay source and destination IPs and identification
fields. The TTL decreases by one after forwarding through each router.
Result: PASS - Wireshark confirmed that overlay packet ID 1 was forwarded from Host 4 through Router 1 with its TTL
decreasing from 3 to 2. The annotated capture is saved as tests/wireshark_annotated.png.




3. AI USAGE
 1) (Emma) AI was used to help implement the longest prefix matching rule, specifically, creating the mask and comparing it to other prefixes.
    Tool: Claude 5.5
    What I asked: "Can you help me with adding a check for the longest prefix matching between the destination address (dest) and
        the current hosts prefix (hlinks[i].prefix_net)?"
    Changes: No changes were made to the code given by the AI
    The piece of code added from AI was:
    /*
    //create the prefix mask for comparison
       uint32_t mask = (len == 0) ? 0 : (0xFFFFFFFFu << (32 - len));
       if ((dest & mask) == (cfg->hlinks[i].prefix_net & mask) && len > best_len) {
        ...
       }
    */
    Useful Notes About Understanding:
    - 0xFFFFFFFFu is 32 ones in binary, and the trailing u makes the number an unsigned int
    - The 32 represents the maximum ammount of bits in an IP address, and we subtract the length (len) of the current prefix to
        make the mask have only as many 1's as we need, so the mask for a /24 prefix would look like 11111111 11111111 11111111 00000000
    - the '?' char works like: "condition ? value_if_true : value_if_false", so in english the line is read: "If the length
        of the current prefix is 0, then there should be a mask of 0 assigned (all prefixes match), otherwise calculate the mask."
    This piece of code works by applying the current mask to the destination address ("dest & mask" piece of code) and the prefix 
    ("cfg->hlinks[i].prefix_net & mask" piece of code) to remove the trailing parts of the IPs that dont need to be compared, and then 
    checking if they match, AND if they have the most bits so far (longest prefix match!)

2) (Conner) ChatGPT (OpenAI) was used to assist with understanding project requirements, reviewing C code, 
debugging the receiver implementation, and developing the test plan.

Tool: ChatGPT

What I asked: Questions about constructing and parsing overlay IPv4/UDP packets, interpreting identification 
fields, tracking missing packets, handling duplicate packets, and verifying the implementation using Wireshark.

Changes: AI suggestions were reviewed before implementation. Some suggestions were simplified or rejected. 
For example, ChatGPT suggested reconstructing received files in packet identification order, but this was 
not implemented because the specification did not require reordering.

ChatGPT also helped design the seven test cases and interpret packet captures. The tests were performed 
manually, and results were verified against the program's output and Wireshark.



4. CODE AUDIT

Function audited: build_packet() in main.c

Purpose:
This function constructs an overlay IPv4 packet containing an IPv4 header, UDP header, and payload. It fills
in the header fields, converts multi-byte values to network byte order, and copies the payload into the packet buffer.

Verification method:
The function was audited by comparing its output against a Wireshark capture of a file transfer from 
Host 4 (1.2.3.1) to Host 5 (4.5.6.1).

Frame 4 of the capture contains a 45-byte file-data payload. The expected overlay packet length is 20 bytes
for IPv4, 8 bytes for UDP, and 45 bytes of payload, for a total of 73 bytes.

Observed values:
IPv4 version and header length: 0x45
IPv4 total length: 73 bytes (0x0049)
IPv4 identification: 1 (0x0001)
IPv4 TTL: 3
IPv4 protocol: 17 (UDP)
Source overlay IP: 1.2.3.1
Destination overlay IP: 4.5.6.1
Source overlay UDP port: 5000
Destination overlay UDP port: 6000
UDP length: 53 bytes (0x0035)

All inspected fields matched their expected values. The multi-byte fields were correctly represented in network byte order, and the payload length matched the transmitted data.

Result: PASS - No defects were found in the inspected packet construction behavior.

Evidence: tests/wireshark_annotated.png and tests/overlay_capture.pcap.


5. KNOWN LIMITATIONS

The receiver appends file data in the order packets arrive. It does not reorder data packets based on 
their identification numbers.

The receiver uses 16-bit IPv4 identification values to track missing packets. Identification wraparound is 
not handled.

A missing packet at the end of a transfer cannot be detected using the highest received identification number,
as noted in the project specification.

The receiver uses a single global array to track received packet identification numbers, rather than maintaining 
separate tracking for each sender. As a result, multiple sequential transfers to the same receiving process
may be incorrectly identified as duplicate packets, causing incorrect file reconstruction and statistics.

The sender introduces a 1 ms delay between transmitted packets to reduce packet loss during large transfers.
This slightly reduces transmission throughput.