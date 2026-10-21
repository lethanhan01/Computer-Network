#define _GNU_SOURCE
#include "proto.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define ERR_NON_ALPHANUMERIC "Error: String contains non-alphanumeric characters"

static void sigchld_handler(int sig)
{
    (void)sig;
    int saved_errno = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved_errno;
}

static int parse_int(const char *s, int *out)
{
    if (!s || !*s) return 0;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') return 0;
    *out = (int)v;
    return 1;
}

static int is_alphanumeric_str(const char *str)
{
    if (!str || !*str) return 0;
    for (int i = 0; str[i] != '\0'; i++) {
        if (!isalnum((unsigned char)str[i])) {
            return 0;
        }
    }
    return 1;
}

static void serve_client(int sock, const char *cli_ip, int cli_port,
                         int buf_chunks, int drain_ms, int ack_loss)
{
    (void)buf_chunks;
    (void)drain_ms;
    (void)ack_loss;

    uint8_t payload[MAX_PAYLOAD + 1];
    frame_hdr_t h;

    while (1) {
        int r = recv_frame(sock, &h, payload);
        if (r == RF_EOF) {
            break;
        }
        if (r == RF_ERR) {
            break;
        }
        if (r == RF_CRC || r == RF_PROTO) {
            continue;
        }

        if (h.type == T_STR) {
            payload[h.len] = '\0';
            printf("[%s:%d] Received string: \"%s\"\n", cli_ip, cli_port, (char *)payload);
            fflush(stdout);

            if (!is_alphanumeric_str((char *)payload)) {
                printf("[%s:%d] -> %s. Error message sent.\n", cli_ip, cli_port, ERR_NON_ALPHANUMERIC);
                fflush(stdout);
                send_frame(sock, T_ERR, 0, 0, ERR_NON_ALPHANUMERIC, (uint32_t)strlen(ERR_NON_ALPHANUMERIC));
            } else {
                char md5_hex[33];
                char letters[33];
                char digits[33];

                md5_buf_hex(payload, h.len, md5_hex);
                split_md5(md5_hex, letters, digits);

                printf("    MD5          : %s\n", md5_hex);
                printf("    Letters      : %s\n", letters);
                printf("    Digits       : %s\n", digits);
                fflush(stdout);

                send_frame(sock, T_LETTERS, 0, 0, letters, (uint32_t)strlen(letters));
                send_frame(sock, T_DIGITS, 0, 0, digits, (uint32_t)strlen(digits));
            }
        } else if (h.type == T_FBEGIN) {
            /* Placeholder cho Che do 2 (se hoan thien o buoc Sliding Window) */
            if (h.len < 8) {
                const char err[] = "Error: Invalid file name";
                send_frame(sock, T_ERR, 0, 0, err, (uint32_t)strlen(err));
                continue;
            }
            char filename[MAX_NAME + 1];
            size_t name_len = h.len - 8;
            if (name_len > MAX_NAME) name_len = MAX_NAME;
            memcpy(filename, payload + 8, name_len);
            filename[name_len] = '\0';

            /* Kiem tra ten file hop le */
            int valid_name = 1;
            if (name_len == 0 || strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0) {
                valid_name = 0;
            }
            for (size_t i = 0; i < name_len; i++) {
                if (filename[i] == '/' || filename[i] == '\\' || filename[i] == '\0') {
                    valid_name = 0;
                    break;
                }
            }

            if (!valid_name) {
                printf("[%s:%d] -> Error: Invalid file name. Error message sent.\n", cli_ip, cli_port);
                fflush(stdout);
                const char err[] = "Error: Invalid file name";
                send_frame(sock, T_ERR, 0, 0, err, (uint32_t)strlen(err));
                continue;
            }

            /* Tra ACK seq=0, wnd=buf_chunks ban dau */
            send_frame(sock, T_ACK, (uint16_t)buf_chunks, 0, NULL, 0);
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s PortNumber [BufferChunks] [DrainMs] [AckLoss%%]\n", argv[0]);
        fprintf(stderr, "Example: %s 5500\n", argv[0]);
        return 1;
    }

    int port = 0;
    if (!parse_int(argv[1], &port) || port < 1 || port > 65535) {
        fprintf(stderr, "Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        return 1;
    }

    int buffer_chunks = DEFAULT_BUF;
    if (argc >= 3) {
        if (!parse_int(argv[2], &buffer_chunks) || buffer_chunks < 1 || buffer_chunks > 4096) {
            fprintf(stderr, "Error: BufferChunks must be 1 - 4096\n");
            return 1;
        }
    }

    int drain_ms = 0;
    if (argc >= 4) {
        if (!parse_int(argv[3], &drain_ms) || drain_ms < 0 || drain_ms > 10000) {
            fprintf(stderr, "Error: DrainMs must be 0 - 10000\n");
            return 1;
        }
    }

    int ack_loss = 0;
    if (argc >= 5) {
        if (!parse_int(argv[4], &ack_loss) || ack_loss < 0 || ack_loss > 90) {
            fprintf(stderr, "Error: AckLoss%% must be 0 - 90\n");
            return 1;
        }
    }

    /* Thiet lap bat tin hieu SIGCHLD de tranh zombie */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock == -1) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    if (setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt SO_REUSEADDR");
        close(listen_sock);
        return 1;
    }

    struct sockaddr_in srv_addr;
    memset(&srv_addr, 0, sizeof(srv_addr));
    srv_addr.sin_family      = AF_INET;
    srv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    srv_addr.sin_port        = htons((uint16_t)port);

    if (bind(listen_sock, (struct sockaddr *)&srv_addr, sizeof(srv_addr)) == -1) {
        perror("bind");
        close(listen_sock);
        return 1;
    }

    if (listen(listen_sock, 10) == -1) {
        perror("listen");
        close(listen_sock);
        return 1;
    }

    printf("TCP server started at port %d. Waiting for clients...\n", port);
    fflush(stdout);

    while (1) {
        struct sockaddr_in cli_addr;
        socklen_t addr_len = sizeof(cli_addr);
        int conn_sock = accept(listen_sock, (struct sockaddr *)&cli_addr, &addr_len);
        if (conn_sock == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            close(conn_sock);
            continue;
        }

        if (pid == 0) {
            /* Tien trinh con */
            close(listen_sock);

            /* Bat TCP_NODELAY */
            int nodelay = 1;
            setsockopt(conn_sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

            char cli_ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &cli_addr.sin_addr, cli_ip, sizeof(cli_ip));
            int cli_port = ntohs(cli_addr.sin_port);

            printf("[%s:%d] Client connected.\n", cli_ip, cli_port);
            fflush(stdout);

            serve_client(conn_sock, cli_ip, cli_port, buffer_chunks, drain_ms, ack_loss);

            printf("[%s:%d] Client disconnected.\n", cli_ip, cli_port);
            fflush(stdout);

            close(conn_sock);
            exit(0);
        } else {
            /* Tien trinh cha */
            close(conn_sock);
        }
    }

    close(listen_sock);
    return 0;
}
