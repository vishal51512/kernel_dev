#pragma once
void command(char *line);
char *word(char **s);
unsigned number(const char *s);
void edit(const char *name);
void clock_print(void);
extern volatile unsigned ticks;
void smp_init(void);
void checksum(const char *file);
int network(const char *, const char *, char *);
void ask(char *text);
void suggest(const char *op);
void monitor(void);
