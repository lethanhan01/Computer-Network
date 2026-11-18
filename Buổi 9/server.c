/**
 * @file server.c
 * @brief Khung TCP Server don tien trinh dung select() cho HW9.
 * Hoc phan: IT4062 - Lap trinh mang
 */

#include <fcntl.h>
#include <signal.h>
#include <sys/select.h>
#include "protocol.h"

#define MAX_CLIENTS    (FD_SETSIZE - 4)
#define LISTEN_BACKLOG 256
#define INBUF_INIT_CAP 8192

typedef enum {
    STATE_HEADER = 0,   /* Dang doc dong lenh ket thuc bang '\n' */
    STATE_STR_BODY,     /* Dang doc du body_need byte cho lenh STR */
    STATE_FILE_BODY     /* Dang doc du body_need byte cho lenh FILE */
} conn_state_t;

typedef struct {
    int fd;                         /* -1 neu slot dang trong */
    char ip[INET_ADDRSTRLEN];
    int port;
    conn_state_t state;

    /* Input buffer rieng tung client de xu ly phan manh / gop lenh */
    char *inbuf;
    size_t inlen;
    size_t incap;

    /* Trang thai xu ly lenh STR / FILE dang do */
    size_t body_need;
    size_t body_got;
    FILE *file_fp;
    char file_path[512];
    char file_name[256];

    /* Output buffer rieng de gui non-blocking va xa het truoc khi dong */
    char *outbuf;
    size_t out_len;
    size_t out_sent;
    int closing;
} conn_t;

static int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static void conn_init(conn_t *conn) {
    memset(conn, 0, sizeof(*conn));
    conn->fd = -1;
    conn->state = STATE_HEADER;
}

static void conn_close(conn_t *conn) {
    if (conn->fd < 0) {
        return;
    }
    printf("[%s:%d] Client disconnected.\n", conn->ip, conn->port);
    fflush(stdout);

    close(conn->fd);
    if (conn->file_fp) {
        fclose(conn->file_fp);
    }
    free(conn->inbuf);
    free(conn->outbuf);
    conn_init(conn);
}

static void accept_new_clients(int listen_sock, conn_t clients[]) {
    while (1) {
        struct sockaddr_in cli_addr;
        socklen_t addr_len = sizeof(cli_addr);
        int client_fd = accept(listen_sock, (struct sockaddr *)&cli_addr, &addr_len);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            perror("accept");
            break;
        }

        if (client_fd >= FD_SETSIZE || set_nonblocking(client_fd) < 0) {
            close(client_fd);
            continue;
        }

        int slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd < 0) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            close(client_fd);
            continue;
        }

        conn_init(&clients[slot]);
        clients[slot].fd = client_fd;
        inet_ntop(AF_INET, &cli_addr.sin_addr, clients[slot].ip, sizeof(clients[slot].ip));
        clients[slot].port = ntohs(cli_addr.sin_port);

        printf("[%s:%d] Client connected.\n", clients[slot].ip, clients[slot].port);
        fflush(stdout);
    }
}

static void handle_client_read(conn_t *conn) {
    char tmp[CHUNK_SIZE];
    ssize_t n = recv(conn->fd, tmp, sizeof(tmp), 0);

    if (n == 0) {
        conn_close(conn);
        return;
    }
    if (n < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            return;
        }
        conn_close(conn);
        return;
    }

    size_t needed = conn->inlen + (size_t)n;
    if (needed > conn->incap) {
        size_t new_cap = conn->incap ? conn->incap : INBUF_INIT_CAP;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        char *grown = realloc(conn->inbuf, new_cap);
        if (!grown) {
            conn_close(conn);
            return;
        }
        conn->inbuf = grown;
        conn->incap = new_cap;
    }
    memcpy(conn->inbuf + conn->inlen, tmp, (size_t)n);
    conn->inlen += (size_t)n;

    /* TODO (Buoc 2): parse va xu ly state machine STR / FILE trong conn->inbuf */
    conn->inlen = 0;
}

static void handle_client_write(conn_t *conn) {
    if (conn->out_sent < conn->out_len) {
        ssize_t n = send(conn->fd, conn->outbuf + conn->out_sent,
                         conn->out_len - conn->out_sent, 0);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }
            conn_close(conn);
            return;
        }
        conn->out_sent += (size_t)n;
    }

    if (conn->out_sent >= conn->out_len) {
        conn->out_len = 0;
        conn->out_sent = 0;
        if (conn->closing) {
            conn_close(conn);
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s PortNumber\n", argv[0]);
        fprintf(stderr, "Example: %s 5500\n", argv[0]);
        return 1;
    }

    int port;
    if (!parse_and_validate_port(argv[1], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        fprintf(stderr, "Usage: %s PortNumber\n", argv[0]);
        return 1;
    }

    /* Tranh server bi tat dot ngot boi SIGPIPE khi client ngat ket noi giua chung */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }

    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    if (setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(listen_sock);
        return 1;
    }

    if (listen_sock >= FD_SETSIZE || set_nonblocking(listen_sock) < 0) {
        perror("set_nonblocking");
        close(listen_sock);
        return 1;
    }

    struct sockaddr_in srv_addr;
    memset(&srv_addr, 0, sizeof(srv_addr));
    srv_addr.sin_family = AF_INET;
    srv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    srv_addr.sin_port = htons(port);

    if (bind(listen_sock, (struct sockaddr *)&srv_addr, sizeof(srv_addr)) < 0) {
        perror("bind");
        close(listen_sock);
        return 1;
    }

    if (listen(listen_sock, LISTEN_BACKLOG) < 0) {
        perror("listen");
        close(listen_sock);
        return 1;
    }

    conn_t clients[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++) {
        conn_init(&clients[i]);
    }

    printf("TCP server started at port %d. Waiting for clients...\n", port);
    fflush(stdout);

    while (1) {
        fd_set read_fds;
        fd_set write_fds;
        FD_ZERO(&read_fds);
        FD_ZERO(&write_fds);

        FD_SET(listen_sock, &read_fds);
        int max_fd = listen_sock;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int fd = clients[i].fd;
            if (fd < 0) continue;
            if (!clients[i].closing) {
                FD_SET(fd, &read_fds);
            }
            if (clients[i].out_len > clients[i].out_sent) {
                FD_SET(fd, &write_fds);
            }
            if (fd > max_fd) {
                max_fd = fd;
            }
        }

        int ready = select(max_fd + 1, &read_fds, &write_fds, NULL, NULL);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        if (FD_ISSET(listen_sock, &read_fds)) {
            accept_new_clients(listen_sock, clients);
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd < 0) continue;
            int fd = clients[i].fd;
            if (FD_ISSET(fd, &read_fds)) {
                handle_client_read(&clients[i]);
            }
            if (clients[i].fd >= 0 && FD_ISSET(fd, &write_fds)) {
                handle_client_write(&clients[i]);
            }
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        conn_close(&clients[i]);
    }
    close(listen_sock);
    return 0;
}
