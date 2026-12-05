#include "link.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
static int fd=-1;static struct sockaddr_in peer;static uint8_t queue[64];static unsigned head,count,over;
int link_open(const char *bindip,const char *peerip){struct sockaddr_in local={0},remote={0};local.sin_family=remote.sin_family=AF_INET;local.sin_port=htons(40405);remote.sin_port=htons(40404);if(inet_pton(AF_INET,bindip,&local.sin_addr)!=1||inet_pton(AF_INET,peerip,&remote.sin_addr)!=1)return 0;link_close();peer=remote;fd=socket(AF_INET,SOCK_DGRAM,0);if(fd<0)return 0;if(bind(fd,(void*)&local,sizeof local)<0||fcntl(fd,F_SETFL,O_NONBLOCK)<0){link_close();return 0;}return 1;}
void link_close(void){if(fd>=0)close(fd);fd=-1;head=count=over=0;}
int link_enabled(void){return fd>=0;}
void link_poll(void){if(fd<0)return;for(int i=0;i<64;i++){uint8_t b[8];struct sockaddr_in src;socklen_t len=sizeof src;ssize_t n=recvfrom(fd,b,sizeof b,0,(void*)&src,&len);if(n<0)break;if(n!=1||src.sin_port!=peer.sin_port||src.sin_addr.s_addr!=peer.sin_addr.s_addr)continue;if(count<64){queue[(head+count)%64]=b[0];count++;}else over=1;}}
uint8_t link_status(void){link_poll();return fd<0?0:2|(count!=0)|(over?4:0);}
uint8_t link_read(void){link_poll();if(!count)return 0;uint8_t b=queue[head];head=(head+1)%64;count--;return b;}
void link_send(uint8_t b){if(fd>=0&&sendto(fd,&b,1,0,(void*)&peer,sizeof peer)!=1)over=1;}
void link_clear(void){over=0;}
