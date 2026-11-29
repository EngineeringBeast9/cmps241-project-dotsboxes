#ifndef DAB_NET_H
#define DAB_NET_H
#include "board.h"
#include <pthread.h>

#define NET_QUEUE 64
typedef struct { int sequence; Move move; } NetMessage;
typedef struct {
    int socket_fd;
    pthread_t receiver;
    pthread_mutex_t mutex;
    pthread_cond_t ready;
    NetMessage queue[NET_QUEUE];
    int head, count;
    bool closed;
    char error[128];
} NetSession;

/* TCP is intended for trusted local networks, not untrusted Internet peers. */
bool net_host(NetSession *session, int port);
bool net_join(NetSession *session, const char *host, int port);
bool net_send_move(NetSession *session, int sequence, Move move);
bool net_receive_move(NetSession *session, NetMessage *message);
bool net_is_closed(NetSession *session);
void net_error(NetSession *session, char *buffer, unsigned size);
void net_close(NetSession *session);
#endif
