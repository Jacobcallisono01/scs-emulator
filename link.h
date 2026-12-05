#ifndef SPS_LINK_H
#define SPS_LINK_H
#include <stdint.h>
int link_open(const char *bindip,const char *peerip);
void link_close(void);
int link_enabled(void);
void link_poll(void);
uint8_t link_status(void);
uint8_t link_read(void);
void link_send(uint8_t);
void link_clear(void);
#endif
