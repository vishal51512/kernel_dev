#include "gui.h"
#include "pci.h"
#include "paging.h"
#include "fs.h"
#include "keyboard.h"
#include "vga.h"
#include "shell.h"

enum { W = 800, H = 600, INK = 0x112037, MINT = 0x56e2c0, WHITE = 0xf4faff, GRAY = 0x94b0ca };
static unsigned *fb;
static unsigned *video;
static int back_page;
static unsigned short *cells;
static int active, dirty, cx, cy, winx = 60, winy = 66, app;
static volatile int mx = 400, my = 300, left;
static int oldx, oldy, held, drag, dx, dy;
static char names[256][15], note[FILE_LIMIT + 1], expr[32], answer[16], filename[15] = "notes.txt";
static int files, page;
static const char *titles[] = {"Terminal", "Files", "Notepad", "Calculator"};
static int limit(int n, int hi) { return n < 0 ? 0 : n > hi ? hi : n; }

void graphics_init(void) {
    unsigned slot = pci_find(0x11111234);
    if (!slot)
        return;
    unsigned base = pci_read(slot, 16) & ~15u;
    if (base < 0x1000000 || (base & 0x3fffff))
        return;
    map_device(base);
    video = fb = (void *)base;
}
static void mode(unsigned reg, unsigned val) {
    outw(0x1ce, reg);
    outw(0x1cf, val);
}
static void wait_input(void) {
    for (int n = 0; n < 100000 && (inb(0x64) & 2); n++)
        ;
}
static int response(void) {
    for (int n = 0; n < 100000; n++)
        if (inb(0x64) & 1)
            return inb(0x60);
    return -1;
}
static void mouse_init(void) {
    __asm__ volatile("cli");
    wait_input();
    outb(0x64, 0xa8);
    wait_input();
    outb(0x64, 0x20);
    int conf = response();
    if (conf >= 0) {
        wait_input();
        outb(0x64, 0x60);
        wait_input();
        outb(0x60, (conf | 2) & ~32);
        wait_input();
        outb(0x64, 0xd4);
        wait_input();
        outb(0x60, 0xf4);
        response();
        outb(0x21, 0xf8);
        outb(0xa1, 0xef);
    }
    __asm__ volatile("sti");
}
void mouse_handler(void) {
    static unsigned char p[3];
    static int i;
    unsigned b = inb(0x60);
    if (i || (b & 8))
        p[i++] = b;
    if (i == 3) {
        i = 0;
        mx = limit(mx + (int8_t)p[1], W - 12);
        my = limit(my - (int8_t)p[2], H - 16);
        left = p[0] & 1;
    }
    outb(0xa0, 32);
    outb(0x20, 32);
}
void terminal_changed(unsigned short *data, int x, int y) {
    cells = data;
    cx = x;
    cy = y;
    if (!active) {
        volatile unsigned short *vga = (void *)0xb8000;
        static unsigned short shadow[2000];
        for (int i = 0; i < 2000; i++)
            if (shadow[i] != cells[i])
                vga[i] = shadow[i] = cells[i];
    } else
        dirty = 1;
}
static void rect(int x, int y, int w, int h, unsigned color) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            fb[(y + j) * W + x + i] = color;
}
static void glyph(int x, int y, unsigned char c, unsigned color) {
    const unsigned char *font = (void *)0x6000;
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 8; j++)
            if (font[16 * c + i] & (128 >> j))
                fb[(y + i) * W + x + j] = color;
}
static void label(int x, int y, const char *s, unsigned color) {
    while (*s) {
        glyph(x, y, *s++, color);
        x += 8;
    }
}
static void remember(const char *s) {
    if (files >= 256)
        return;
    int i = 0;
    do
        names[files][i] = s[i];
    while (s[i++]);
    files++;
}
static void open_note(const char *name) {
    int n = 0;
    while (name[n])
        n++;
    if (n >= 15)
        return;
    copy(filename, name, n + 1);
    if (file_read(filename, note, sizeof note) < 0)
        note[0] = 0;
    app = 2;
    dirty = 1;
}
static void select_app(int id) {
    if (id == 2) {
        if (app != 2)
            open_note("notes.txt");
        return;
    }
    app = id;
    dirty = 1;
    if (id == 1) {
        files = page = 0;
        list(remember);
    }
}
static void draw(void) {
    // Draw into the hidden half of the mapped 4 MiB framebuffer.
    back_page ^= 1;
    fb = video + back_page * W * H;
    rect(0, 0, W, H, 0x103348);
    for (int i = 0; i < 15; i++)
        rect(0, 96 + i * 30, W, 30, 0x103348 + 0x010201 * i);
    label(23, 18, "NOVA  /  WORKSPACE", MINT);
    label(539, 18, "F1 - F4   Switch applications", WHITE);
    int x = winx, y = winy;
    rect(x + 6, y + 8, 680, 466, 0x0a2436);
    rect(x, y, 680, 466, INK);
    rect(x, y, 680, 38, 0x213853);
    rect(x + 16, y + 14, 10, 10, MINT);
    label(x + 38, y + 11, titles[app], WHITE);
    label(x + 548, y + 11, "Drag to move", GRAY);
    x += 20;
    y += 50;
    if (!app) {
        for (int i = 0; i < 2000; i++)
            glyph(x + i % 80 * 8, y + i / 80 * 16, cells[i], WHITE);
        rect(x + cx * 8, y + cy * 16 + 14, 8, 2, MINT);
    } else if (app == 1) {
        label(x, y, "Click to open    Backspace: parent    Up / Down: pages", MINT);
        for (int i = 0; i < 15 && page + i < files; i++)
            label(x, y + 30 + i * 24, names[page + i], WHITE);
        if (!files)
            label(x, y + 32, "Empty folder", GRAY);
    } else if (app == 2) {
        label(x, y, filename, MINT);
        label(x + 360, y, "Enter: save    Esc: terminal", GRAY);
        int length = 0;
        while (note[length])
            length++;
        // Keep the insertion point in the last visible row of the window.
        int first = length / 76 > 21 ? (length / 76 - 21) * 76 : 0;
        int i = 0;
        for (; note[first + i]; i++)
            glyph(x + i % 76 * 8, y + 42 + i / 76 * 16, note[first + i], WHITE);
        rect(x + i % 76 * 8, y + 56 + i / 76 * 16, 8, 2, MINT);
    } else {
        label(x, y, "Type an expression, for example 17*23. Press Enter.", GRAY);
        label(x, y + 60, expr, WHITE);
        label(x, y + 100, answer, MINT);
    }
    rect(0, 548, W, 52, INK);
    for (int i = 0; i < 4; i++) {
        int a = 16 + i * 196;
        rect(a, 556, 180, 36, i == app ? MINT : 0x213853);
        glyph(a + 14, 566, '1' + i, i == app ? INK : MINT);
        label(a + 38, 566, titles[i], i == app ? INK : WHITE);
    }
    for (int i = 0; i < 15; i++)
        rect(oldx, oldy + i, 1 + i / 2, 1, WHITE);
    __asm__ volatile("" ::: "memory");
    mode(9, back_page * H);
}
int calculate(char *expr, char *out) {
    unsigned a = 0, b = 0;
    char *p = expr;
    while (*p >= '0' && *p <= '9') {
        if (a > 999)
            return 0;
        a = a * 10 + *p++ - '0';
    }
    if (p == expr || !*p)
        return 0;
    char op = *p++;
    b = number(p);
    if (b > 9999)
        return 0;
    int n;
    if (op == '+')
        n = a + b;
    else if (op == '-')
        n = (int)a - (int)b;
    else if (op == '*')
        n = a * b;
    else if (op == '/' && b)
        n = a / b;
    else
        return 0;
    if (n < 0) {
        *out++ = '-';
        n = -n;
    }
    char rev[12];
    int i = 0;
    do {
        rev[i++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (i)
        *out++ = rev[--i];
    *out = 0;
    return 1;
}
static void click(int x, int y) {
    if (y >= 548 && x >= 16 && x < 800) {
        select_app((x - 16) / 196);
        return;
    }
    x -= winx;
    y -= winy;
    if (x < 0 || x >= 680 || y < 0)
        return;
    if (y < 38) {
        drag = 1;
        dx = x;
        dy = y;
        return;
    }
    if (app == 1 && y >= 80 && y < 440) {
        int i = page + (y - 80) / 24;
        if (i >= files)
            return;
        char *s = names[i];
        int n = 0;
        while (s[n])
            n++;
        if (n && s[n - 1] == '/') {
            s[n - 1] = 0;
            change_dir(s);
            select_app(1);
        } else
            open_note(s);
    }
}
void desktop_poll(void) {
    if (!active)
        return;
    int x = mx, y = my, b = left;
    if (x != oldx || y != oldy || b != held)
        dirty = 1;
    if (b && !held)
        click(x, y);
    if (!b)
        drag = 0;
    if (drag) {
        winx = limit(x - dx, 120);
        winy = limit(y - dy, 80);
    }
    held = b;
    oldx = x;
    oldy = y;
    if (dirty) {
        dirty = 0;
        draw();
    }
}
int gui_key(char c) {
    if (!active)
        return 0;
    if (c >= 3 && c <= 6) {
        select_app(c - 3);
        return 1;
    }
    if (c == 27) {
        select_app(0);
        return 1;
    }
    if (!app)
        return 0;
    if (app == 1) {
        if (c == '\b') {
            change_dir("..");
            select_app(1);
        }
        if (c == 1 && page)
            page -= 15;
        if (c == 2 && page + 15 < files)
            page += 15;
    } else {
        char *s = app == 2 ? note : expr;
        int n = 0;
        while (s[n])
            n++;
        if (c == '\b' && n)
            s[n - 1] = 0;
        if (c >= 32 && n < (app == 2 ? FILE_LIMIT : 31)) {
            s[n] = c;
            s[n + 1] = 0;
        }
        if (c == '\n') {
            if (app == 2) {
                int ok = file_write(filename, note, 0);
                select_app(0);
                vga_print(ok ? "\nSaved\nnova> " : "\nSave failed\nnova> ");
            } else {
                if (!calculate(expr, answer))
                    copy(answer, "Invalid", 8);
                expr[0] = 0;
            }
        }
    }
    dirty = 1;
    return 1;
}
void desktop(void) {
    if (!fb) {
        vga_print("Use -vga std\n");
        return;
    }
    if (!active) {
        mode(4, 0);
        mode(1, W);
        mode(2, H);
        mode(3, 32);
        mode(4, 0x41);
        active = 1;
        mouse_init();
    }
    select_app(0);
    vga_print("Desktop ready\n");
}
