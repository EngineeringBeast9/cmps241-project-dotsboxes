#define _POSIX_C_SOURCE 200809L
#include "net.h"
#include "input.h"
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

static bool send_all(int fd, const char *text)
{
    size_t remaining = strlen(text);
    while (remaining > 0) {
        ssize_t sent = send(fd, text, remaining, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR)
            continue;
        if (sent <= 0)
            return false;
        text += sent;
        remaining -= (size_t)sent;
    }
    return true;
}

static bool receive_line(int fd, char *buffer, size_t size)
{
    size_t used = 0;
    while (used + 1 < size) {
        char ch;
        ssize_t got = recv(fd, &ch, 1, 0);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0 || ch == '\0')
            return false;
        if (ch == '\n') {
            buffer[used] = '\0';
            return true;
        }
        buffer[used++] = ch;
    }
    return false;
}

static void set_closed(NetSession *session, const char *reason)
{
    pthread_mutex_lock(&session->mutex);
    if (!session->closed)
        snprintf(session->error, sizeof(session->error), "%s", reason);
    session->closed = true;
    pthread_cond_broadcast(&session->ready);
    pthread_mutex_unlock(&session->mutex);
}

static void *receive_worker(void *argument)
{
    NetSession *session = argument;
    char line[128];
    while (receive_line(session->socket_fd, line, sizeof(line))) {
        NetMessage message;
        char *sequence_end;
        if (strncmp(line, "MOVE ", 5) != 0 || (sequence_end = strchr(line + 5, ' ')) == NULL) {
            set_closed(session, "Invalid network message.");
            return NULL;
        }
        *sequence_end = '\0';
        if (!input_integer(line + 5, 1, EDGE_COUNT, &message.sequence) ||
            input_parse_move(sequence_end + 1, &message.move) != INPUT_OK) {
            set_closed(session, "Invalid move frame.");
            return NULL;
        }
        pthread_mutex_lock(&session->mutex);
        if (session->count == NET_QUEUE || session->closed) {
            pthread_mutex_unlock(&session->mutex);
            set_closed(session, "Network inbox overflow or closed session.");
            return NULL;
        }
        session->queue[(session->head + session->count) % NET_QUEUE] = message;
        ++session->count;
        pthread_cond_signal(&session->ready);
        pthread_mutex_unlock(&session->mutex);
    }
    set_closed(session, "Peer disconnected or sent an incomplete/oversized frame.");
    return NULL;
}

static bool start_session(NetSession *session, int fd)
{
    char hello[32];
    struct timeval timeout = {10, 0};
    memset(session, 0, sizeof(*session));
    session->socket_fd = fd;
    (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    if (!send_all(fd, "DAB1 4 5\n") || !receive_line(fd, hello, sizeof(hello)) ||
        strcmp(hello, "DAB1 4 5") != 0) {
        fputs("Network handshake failed (protocol version/board mismatch or timeout).\n", stderr);
        close(fd);
        return false;
    }
    timeout.tv_sec = 0;
    (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    if (pthread_mutex_init(&session->mutex, NULL) != 0) {
        close(fd);
        return false;
    }
    if (pthread_cond_init(&session->ready, NULL) != 0) {
        pthread_mutex_destroy(&session->mutex);
        close(fd);
        return false;
    }
    if (pthread_create(&session->receiver, NULL, receive_worker, session) != 0) {
        pthread_cond_destroy(&session->ready);
        pthread_mutex_destroy(&session->mutex);
        close(fd);
        return false;
    }
    return true;
}

bool net_host(NetSession *session, int port)
{
    struct sockaddr_in address;
    int listener = socket(AF_INET, SOCK_STREAM, 0), fd, enabled = 1;
    if (listener < 0) {
        perror("socket");
        return false;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons((unsigned short)port);
    (void)setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 || listen(listener, 1) < 0) {
        perror("host");
        close(listener);
        return false;
    }
    printf("Hosting on TCP port %d. Waiting for Player B (Ctrl-C to cancel)...\n", port);
    fflush(stdout);
    do { fd = accept(listener, NULL, NULL); } while (fd < 0 && errno == EINTR);
    close(listener);
    if (fd < 0) {
        perror("accept");
        return false;
    }
    return start_session(session, fd);
}

bool net_join(NetSession *session, const char *host, int port)
{
    struct addrinfo hints, *addresses, *item;
    char service[16];
    int fd = -1, status;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    snprintf(service, sizeof(service), "%d", port);
    status = getaddrinfo(host, service, &hints, &addresses);
    if (status != 0) {
        fprintf(stderr, "Address lookup: %s\n", gai_strerror(status));
        return false;
    }
    for (item = addresses; item != NULL; item = item->ai_next) {
        int flags;
        fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);
        if (fd < 0)
            continue;
        flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0) {
            status = connect(fd, item->ai_addr, item->ai_addrlen);
            if (status < 0 && errno == EINPROGRESS) {
                struct pollfd descriptor = {fd, POLLOUT, 0};
                int error = 0;
                socklen_t length = sizeof(error);
                status = poll(&descriptor, 1, 10000);
                if (status > 0 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0)
                    status = error == 0 ? 0 : -1;
                else
                    status = -1;
            }
            if (status == 0 && fcntl(fd, F_SETFL, flags) == 0)
                break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(addresses);
    if (fd < 0) {
        fputs("Could not connect (check host, port, firewall, and VM network).\n", stderr);
        return false;
    }
    return start_session(session, fd);
}

bool net_send_move(NetSession *session, int sequence, Move move)
{
    char line[128];
    snprintf(line, sizeof(line), "MOVE %d %d %d %d %d\n", sequence,
             move.r1, move.c1, move.r2, move.c2);
    if (!send_all(session->socket_fd, line)) {
        set_closed(session, "Could not send move: peer disconnected.");
        return false;
    }
    return true;
}

bool net_receive_move(NetSession *session, NetMessage *message)
{
    pthread_mutex_lock(&session->mutex);
    while (session->count == 0 && !session->closed)
        pthread_cond_wait(&session->ready, &session->mutex);
    if (session->count == 0) {
        pthread_mutex_unlock(&session->mutex);
        return false;
    }
    *message = session->queue[session->head];
    session->head = (session->head + 1) % NET_QUEUE;
    --session->count;
    pthread_mutex_unlock(&session->mutex);
    return true;
}

bool net_is_closed(NetSession *session)
{
    bool closed;
    pthread_mutex_lock(&session->mutex);
    closed = session->closed;
    pthread_mutex_unlock(&session->mutex);
    return closed;
}

void net_error(NetSession *session, char *buffer, unsigned size)
{
    pthread_mutex_lock(&session->mutex);
    snprintf(buffer, size, "%s", session->error);
    pthread_mutex_unlock(&session->mutex);
}

void net_close(NetSession *session)
{
    set_closed(session, "Session closed.");
    shutdown(session->socket_fd, SHUT_RDWR);
    pthread_join(session->receiver, NULL);
    close(session->socket_fd);
    pthread_cond_destroy(&session->ready);
    pthread_mutex_destroy(&session->mutex);
}
