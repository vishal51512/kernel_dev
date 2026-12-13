#pragma once
void graphics_init(void);
void desktop(void);
void mouse_handler(void);
void desktop_poll(void);
void terminal_changed(unsigned short *cells, int x, int y);
int calculate(char *expr, char *out);
int gui_key(char c);
