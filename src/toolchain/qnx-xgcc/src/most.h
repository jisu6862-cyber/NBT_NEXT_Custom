#ifndef MOST_H
#define MOST_H
extern int most_verbose;
int most_open(const char *clientName);
int most_up(void);
unsigned most_device(void);
int most_send(unsigned dst, unsigned fblock, unsigned inst, unsigned fkt, unsigned op, unsigned tx,
              unsigned varTag, unsigned varVal, const unsigned char *data, unsigned n);
#endif