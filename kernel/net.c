// Polled RTL8139 and a single-request IPv4 client for QEMU user networking.
#include "fs.h"
#include "memory.h"
#include "pci.h"
#include "shell.h"
#include "vga.h"
typedef uint8_t byte;
static unsigned io, rxpos, txid, ip, router, dns, mask;
static byte mac[6], peer[6], rx[8192 + 16 + 2048] __attribute__((aligned(256)));
static byte tx[4][1536] __attribute__((aligned(16)));
static byte packet[1536], frame[1536];
static unsigned get16(const byte *p) { return p[0] * 256 + p[1]; }
static unsigned get32(const byte *p) { return get16(p) << 16 | get16(p + 2); }
static void put16(byte *p, unsigned n) {
    p[0] = n >> 8;
    p[1] = n;
}
static void put32(byte *p, unsigned n) {
    put16(p, n >> 16);
    put16(p + 2, n);
}
static void address(unsigned a) {
    for (int j = 24; j >= 0; j -= 8) {
        decimal((a >> j) & 255);
        if (j)
            vga_putchar('.');
    }
}
static int init(void) {
    if (io)
        return 1;
    unsigned slot = pci_find(0x813910ec);
    if (!slot)
        return 0;
    io = pci_read(slot, 16) & ~3u;
    pci_read(slot, 4);
    outw(0xcfc, 5);
    outb(io + 0x52, 0);
    outb(io + 55, 16);
    for (int i = 0; i < 100000 && (inb(io + 55) & 16); i++)
        ;
    if (inb(io + 55) & 16) {
        io = 0;
        return 0;
    }
    for (int i = 0; i < 6; i++)
        mac[i] = inb(io + i);
    outl(io + 48, (uintptr_t)rx);
    outw(io + 60, 0);
    outb(io + 55, 12);
    outl(io + 68, 0x8a);
    return 1;
}
static void transmit(unsigned n) {
    unsigned id = txid++ % 4;
    if (n < 60)
        n = 60;
    for (int i = 0; i < 100000 && !(inl(io + 16 + 4 * id) & 8192); i++)
        ;
    copy(tx[id], packet, n);
    outl(io + 32 + 4 * id, (uintptr_t)tx[id]);
    outl(io + 16 + 4 * id, n);
}
static int receive(void) {
    if (inb(io + 55) & 1)
        return 0;
    __asm__ volatile("" ::: "memory");
    byte *s = rx + rxpos;
    unsigned n = s[2] + 256 * s[3];
    if (n == 0xfff0)
        return 0;
    if (n < 4 || n > 1522) {
        io = rxpos = ip = 0;
        return -1;
    }
    copy(frame, s + 4, n - 4);
    rxpos = ((rxpos + n + 7) & ~3u) % 8192;
    outw(io + 56, rxpos - 16);
    outw(io + 62, 0xffff);
    return n - 4;
}
static void eth(const byte *dest, unsigned type) {
    memset(packet, 0, sizeof packet);
    copy(packet, dest, 6);
    copy(packet + 6, mac, 6);
    put16(packet + 12, type);
}
static void arp(unsigned target, const byte *hw) {
    byte broad[6];
    memset(broad, 255, 6);
    eth(hw ? hw : broad, 0x806);
    byte *p = packet + 14;
    put16(p, 1);
    put16(p + 2, 0x800);
    p[4] = 6;
    p[5] = 4;
    put16(p + 6, hw ? 2 : 1);
    copy(p + 8, mac, 6);
    put32(p + 14, ip);
    if (hw)
        copy(p + 18, hw, 6);
    put32(p + 24, target);
    transmit(42);
}
static unsigned sum(const byte *p, unsigned n, unsigned s) {
    while (n > 1) {
        s += get16(p);
        p += 2;
        n -= 2;
    }
    if (n)
        s += *p << 8;
    while (s >> 16)
        s = (s & 65535) + (s >> 16);
    return (~s) & 65535;
}
static void ipv4(unsigned dst, unsigned proto, unsigned len) {
    eth(peer, 0x800);
    byte *p = packet + 14;
    p[0] = 0x45;
    put16(p + 2, 20 + len);
    p[8] = 64;
    p[9] = proto;
    put32(p + 12, ip);
    put32(p + 16, dst);
    put16(p + 10, sum(p, 20, 0));
}
// Return the transport length. ARP requests are serviced while awaiting
// replies.
static int wait_packet(unsigned src, unsigned proto, unsigned port, unsigned local) {
    unsigned start = ticks;
    while (ticks - start < 180) {
        int n = receive();
        if (n < 0)
            return 0;
        if (!n) {
            __asm__ volatile("hlt");
            continue;
        }
        if (n < 42)
            continue;
        byte *p = frame + 14;
        if (get16(frame + 12) == 0x806) {
            if (get16(p + 6) == 1 && ip && get32(p + 24) == ip)
                arp(get32(p + 14), p + 8);
            if (!proto && get16(p + 6) == 2 && get32(p + 14) == src) {
                copy(peer, p + 8, 6);
                return 1;
            }
            continue;
        }
        if (!proto || get16(frame + 12) != 0x800 || p[0] != 0x45 || p[9] != proto ||
            sum(p, 20, 0) || (get16(p + 6) & 0x3fff) || (src && get32(p + 12) != src) ||
            (ip && get32(p + 16) != ip))
            continue;
        int len = (int)get16(p + 2) - 20;
        if (len < 8 || len > n - 34)
            continue;
        if (port && (get16(p + 20) != port || get16(p + 22) != local))
            continue;
        if (proto == 17 && (get16(p + 24) != (unsigned)len))
            continue;
        return len;
    }
    return 0;
}
static int route(unsigned dst) {
    unsigned via = ((ip ^ dst) & mask) ? router : dst;
    arp(via, 0);
    return wait_packet(via, 0, 0, 0);
}
static byte *udp(unsigned dst, unsigned srcport, unsigned port, unsigned n) {
    ipv4(dst, 17, n + 8);
    byte *p = packet + 34;
    put16(p, srcport);
    put16(p + 2, port);
    put16(p + 4, n + 8);
    return p + 8;
}
static int dhcp(void) {
    memset(peer, 255, 6);
    unsigned offer = 0, server = 0;
    for (int stage = 1; stage <= 3; stage += 2) {
        byte *p = udp(~0u, 68, 67, 300);
        p[0] = 1;
        p[1] = 1;
        p[2] = 6;
        put32(p + 4, 0x4e4f5641);
        p[10] = 128;
        copy(p + 28, mac, 6);
        put32(p + 236, 0x63825363);
        p[240] = 53;
        p[241] = 1;
        p[242] = stage;
        unsigned i = 243;
        if (stage == 3) {
            p[i++] = 50;
            p[i++] = 4;
            put32(p + i, offer);
            i += 4;
            p[i++] = 54;
            p[i++] = 4;
            put32(p + i, server);
            i += 4;
        }
        p[i++] = 55;
        p[i++] = 3;
        p[i++] = 1;
        p[i++] = 3;
        p[i++] = 6;
        p[i] = 255;
        transmit(342);
        int n = wait_packet(0, 17, 67, 68) - 8;
        p = frame + 42;
        if (n < 244 || p[0] != 2 || get32(p + 4) != 0x4e4f5641 || get32(p + 236) != 0x63825363)
            return 0;
        offer = get32(p + 16);
        int type = 0;
        for (int j = 240; j < n;) {
            int opt = p[j++];
            if (opt == 255)
                break;
            if (!opt)
                continue;
            if (j >= n)
                return 0;
            int size = p[j++];
            if (j + size > n)
                return 0;
            if (opt == 53 && size == 1)
                type = p[j];
            if (size >= 4) {
                unsigned v = get32(p + j);
                if (opt == 54)
                    server = v;
                if (opt == 1)
                    mask = v;
                if (opt == 3)
                    router = v;
                if (opt == 6)
                    dns = v;
            }
            j += size;
        }
        if (type != (stage == 1 ? 2 : 5) || !offer || !server)
            return 0;
    }
    ip = offer;
    return 1;
}
static unsigned parse_ip(const char *s) {
    unsigned ip4 = 0;
    for (int i = 0; i < 4; i++) {
        if (*s < '0' || *s > '9')
            return 0;
        unsigned n = 0;
        while (*s >= '0' && *s <= '9') {
            n = n * 10 + *s++ - '0';
            if (n > 255)
                return 0;
        }
        if (i != 3 && *s++ != '.')
            return 0;
        ip4 = ip4 * 256 + n;
    }
    return *s ? 0 : ip4;
}
static int skip_name(byte *p, int i, int n) {
    while (i < n) {
        int len = p[i++];
        if (!len)
            return i;
        if (len >= 192)
            return i + 1;
        i += len;
    }
    return n;
}
static unsigned resolve(const char *host, unsigned resolver, unsigned port) {
    unsigned a = parse_ip(host);
    if (a || !*host)
        return a;
    if (!resolver || !port || port > 65535 || !route(resolver))
        return 0;
    byte q[128] = {0};
    int j = 12;
    put16(q, 0x4e41);
    q[2] = 1;
    q[5] = 1;
    while (*host) {
        int pos = j++;
        while (*host && *host != '.' && j < 120)
            q[j++] = *host++;
        if (j >= 120 || j == pos + 1 || j - pos > 64)
            return 0;
        q[pos] = j - pos - 1;
        if (*host)
            host++;
    }
    j++;
    put16(q + j, 1);
    put16(q + j + 2, 1);
    j += 4;
    copy(udp(resolver, 41000, port, j), q, j);
    transmit(42 + j);
    int n = wait_packet(resolver, 17, port, 41000) - 8;
    byte *p = frame + 42;
    if (n < j || get16(p) != 0x4e41 || !(p[2] & 128) || get16(p + 4) != 1)
        return 0;
    int i = skip_name(p, 12, n) + 4;
    for (unsigned k = 0; k < get16(p + 6) && i < n; k++) {
        i = skip_name(p, i, n);
        if (i + 10 > n)
            return 0;
        int len = get16(p + i + 8);
        if (i + 10 + len > n)
            return 0;
        if (get16(p + i) == 1 && len == 4)
            return get32(p + i + 10);
        i += 10 + len;
    }
    return 0;
}
static int ping(unsigned dst) {
    ipv4(dst, 1, 16);
    byte *p = packet + 34;
    p[0] = 8;
    put16(p + 4, 123);
    p[7] = 1;
    put16(p + 2, sum(p, 16, 0));
    transmit(50);
    int n = wait_packet(dst, 1, 0, 0);
    p = frame + 34;
    return n >= 8 && !p[0] && get16(p + 4) == 123 && !sum(p, n, 0);
}
static unsigned seq, ack, local = 42000, remote, server_ip;
static void tcp(unsigned flags, const char *data, unsigned len) {
    ipv4(server_ip, 6, 20 + len);
    byte *p = packet + 34;
    put16(p, local);
    put16(p + 2, remote);
    put32(p + 4, seq);
    put32(p + 8, ack);
    p[12] = 0x50;
    p[13] = flags;
    put16(p + 14, 4096);
    if (len)
        copy(p + 20, data, len);
    put16(p + 16, sum(packet + 26, 28 + len, 6 + 20 + len));
    transmit(54 + len);
    seq += len + !!(flags & 3);
}
static int http(unsigned dst, const char *host, unsigned port) {
    if (!port || port > 65535)
        return 0;
    server_ip = dst;
    remote = port;
    local = 42000 + (local + 1) % 1000;
    seq = ticks * 111;
    ack = 0;
    tcp(2, 0, 0);
    byte *p = frame + 34;
    if (wait_packet(dst, 6, port, local) < 20 || (p[13] & 18) != 18 || get32(p + 8) != seq)
        return 0;
    ack = get32(p + 4) + 1;
    tcp(16, 0, 0);
    char request[160] = "GET / HTTP/1.0\r\nHost: ";
    unsigned j = sizeof("GET / HTTP/1.0\r\nHost: ") - 1;
    while (*host && j < 150)
        request[j++] = *host++;
    copy(request + j, "\r\n\r\n", 4);
    tcp(24, request, j + 4);
    unsigned total = 0;
    for (int i = 0; i < 12; i++) {
        int n = wait_packet(dst, 6, port, local);
        if (n < 20 || (p[13] & 4))
            break;
        int off = (p[12] >> 4) * 4;
        if (off < 20 || off > n || get32(p + 4) != ack)
            break;
        for (int k = off; k < n && total < 2048; k++, total++)
            if (p[k] == '\n' || (p[k] >= 32 && p[k] < 127))
                vga_putchar(p[k]);
        ack += n - off;
        if (p[13] & 1) {
            ack++;
            tcp(17, 0, 0);
            vga_putchar('\n');
            return total > 0;
        }
        if (n > off)
            tcp(16, 0, 0);
        if (total >= 2048)
            break;
    }
    tcp(20, 0, 0);
    vga_putchar('\n');
    return total > 0;
}
int network(const char *op, const char *host, char *port) {
    if (!equal(op, "net") && !equal(op, "ping") && !equal(op, "dns") && !equal(op, "http"))
        return 0;
    if (!init() || (!ip && !dhcp())) {
        vga_print("RTL8139 or DHCP unavailable\n");
        return 1;
    }
    if (equal(op, "net")) {
        vga_print("IPv4 ");
        address(ip);
        vga_print(" gateway ");
        address(router);
        vga_print(" DNS ");
        address(dns);
        vga_putchar('\n');
        return 1;
    }
    unsigned resolver = dns, service = 53;
    if (equal(op, "dns") && *port) {
        resolver = parse_ip(word(&port));
        if (*port)
            service = number(port);
    }
    unsigned dst = *host ? resolve(host, resolver, service) : router;
    if (!dst)
        vga_print("Address lookup failed\n");
    else if (equal(op, "dns")) {
        address(dst);
        vga_putchar('\n');
    } else if (!route(dst))
        vga_print("ARP timeout\n");
    else if (equal(op, "ping"))
        vga_print(ping(dst) ? "Echo reply\n" : "No reply\n");
    else if (!http(dst, host, *port ? number(port) : 80))
        vga_print("HTTP failed\n");
    return 1;
}
