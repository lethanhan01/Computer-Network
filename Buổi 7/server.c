#define _GNU_SOURCE
#include "proto.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define ERR_NON_ALPHANUMERIC "Error: String contains non-alphanumeric characters"

typedef struct {
    uint8_t  data[CHUNK_SIZE];
    uint32_t len;
    uint32_t seq;
    int      present;
} chunk_slot_t;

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

static int handle_file_transfer(int sock, const char *cli_ip, int cli_port,
                                int buf_chunks, int drain_ms, int ack_loss,
                                const frame_hdr_t *init_h, const uint8_t *init_payload)
{
    if (init_h->len < 8) {
        const char err[] = "Error: Invalid file name";
        printf("[%s:%d] -> %s. Error message sent.\n", cli_ip, cli_port, err);
        fflush(stdout);
        send_frame(sock, T_ERR, 0, 0, err, (uint32_t)strlen(err));
        return 0;
    }

    uint64_t file_size = get64(init_payload);
    char filename[MAX_NAME + 1];
    size_t name_len = init_h->len - 8;
    if (name_len > MAX_NAME) name_len = MAX_NAME;
    memcpy(filename, init_payload + 8, name_len);
    filename[name_len] = '\0';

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
        return 0;
    }

    mkdir("received_files", 0755);

    char target_path[MAX_NAME + 128];
    snprintf(target_path, sizeof(target_path), "received_files/%s_%d_%s", cli_ip, cli_port, filename);

    int fd = open(target_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("open target file");
        const char err[] = "Error: Cannot create file on server";
        send_frame(sock, T_ERR, 0, 0, err, (uint32_t)strlen(err));
        return 0;
    }

    uint32_t total_chunks = (file_size + CHUNK_SIZE - 1) / CHUNK_SIZE;
    chunk_slot_t *slots = calloc((size_t)buf_chunks, sizeof(chunk_slot_t));
    if (!slots) {
        close(fd);
        unlink(target_path);
        return -1;
    }

    /* Tra ACK ban dau: luon thanh cong (khong bi gia lap drop) */
    send_frame(sock, T_ACK, (uint16_t)buf_chunks, 0, NULL, 0);

    printf("[%s:%d] Receiving file: \"%s\" (%llu bytes, %u chunks, buffer %d chunks)\n",
           cli_ip, cli_port, filename, (unsigned long long)file_size, total_chunks, buf_chunks);
    fflush(stdout);

    uint32_t expected = 0;
    uint32_t next_write = 0;
    uint32_t B = (uint32_t)buf_chunks;
    long long last_activity = now_ms();
    long long next_drain_time = 0;
    md5_t *md5_ctx = md5_new();

    uint64_t dups = 0;
    uint64_t out_of_order = 0;
    uint64_t bad_crc = 0;
    uint64_t outside_window = 0;
    uint64_t acks_sent = 1; /* Tinh ca ACK ban dau */
    uint64_t acks_dropped = 0;
    uint32_t peak_buf = 0;
    uint32_t zero_wnd_advertised = 0;
    int is_text = 1;
    int fend_received = 0;

    uint8_t payload[MAX_PAYLOAD + 1];
    frame_hdr_t h;

    while (1) {
        if (fend_received && next_write == expected && expected == total_chunks) {
            break;
        }

        int poll_timeout = 0;
        long long now = now_ms();
        if (next_write < expected) {
            if (now < next_drain_time) {
                poll_timeout = (int)(next_drain_time - now);
            } else {
                poll_timeout = 0;
            }
        } else {
            long long idle = now - last_activity;
            if (idle >= IDLE_MS) {
                printf("[%s:%d] Transfer timed out (no data for 30 s).\n", cli_ip, cli_port);
                printf("[%s:%d] Partial file removed.\n", cli_ip, cli_port);
                fflush(stdout);
                close(fd);
                unlink(target_path);
                free(slots);
                md5_final_hex(md5_ctx, (char[33]){0});
                return -1;
            }
            poll_timeout = (int)(IDLE_MS - idle);
            if (poll_timeout < 0) poll_timeout = 0;
        }

        struct pollfd pfd;
        pfd.fd = sock;
        pfd.events = POLLIN;
        pfd.revents = 0;

        int pr = poll(&pfd, 1, poll_timeout);
        if (pr < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }

        if (pr > 0 && (pfd.revents & POLLIN)) {
            int rf = recv_frame(sock, &h, payload);
            if (rf == RF_EOF || rf == RF_ERR) {
                printf("[%s:%d] Transfer aborted at chunk %u/%u: connection lost.\n",
                       cli_ip, cli_port, expected, total_chunks);
                printf("[%s:%d] Partial file removed.\n", cli_ip, cli_port);
                fflush(stdout);
                close(fd);
                unlink(target_path);
                free(slots);
                md5_final_hex(md5_ctx, (char[33]){0});
                return -1;
            }
            if (rf == RF_CRC) {
                bad_crc++;
                /* Im lang loai bo, khong gui ACK */
            } else if (rf == RF_PROTO) {
                printf("[%s:%d] Transfer aborted: protocol error.\n", cli_ip, cli_port);
                printf("[%s:%d] Partial file removed.\n", cli_ip, cli_port);
                fflush(stdout);
                close(fd);
                unlink(target_path);
                free(slots);
                md5_final_hex(md5_ctx, (char[33]){0});
                return -1;
            } else if (rf == RF_OK) {
                last_activity = now_ms();
                if (h.type == T_DATA) {
                    uint32_t s = h.seq;
                    if (s < expected) {
                        dups++;
                    } else if (s >= next_write + B) {
                        outside_window++;
                    } else {
                        if (s > expected) {
                            out_of_order++;
                        }
                        chunk_slot_t *slot = &slots[s % B];
                        if (!slot->present || slot->seq != s) {
                            memcpy(slot->data, payload, h.len);
                            slot->len = h.len;
                            slot->seq = s;
                            slot->present = 1;
                        }
                        while (expected < total_chunks &&
                               expected < next_write + B &&
                               slots[expected % B].present &&
                               slots[expected % B].seq == expected) {
                            expected++;
                        }
                        uint32_t cur_occ = expected - next_write;
                        if (cur_occ > peak_buf) peak_buf = cur_occ;
                    }

                    uint16_t wnd = (uint16_t)(next_write + B - expected);
                    if (wnd == 0) zero_wnd_advertised++;
                    if (chance(ack_loss)) {
                        acks_dropped++;
                    } else {
                        send_frame(sock, T_ACK, wnd, expected, NULL, 0);
                        acks_sent++;
                    }
                } else if (h.type == T_PROBE) {
                    uint16_t wnd = (uint16_t)(next_write + B - expected);
                    if (wnd == 0) zero_wnd_advertised++;
                    if (chance(ack_loss)) {
                        acks_dropped++;
                    } else {
                        send_frame(sock, T_ACK, wnd, expected, NULL, 0);
                        acks_sent++;
                    }
                } else if (h.type == T_FEND) {
                    fend_received = 1;
                    /* Ghi not toan bo cac chunk con ton trong bo dem (bo qua drain_ms) */
                    while (next_write < expected) {
                        chunk_slot_t *slot = &slots[next_write % B];
                        if (slot->present && slot->seq == next_write) {
                            if (slot->len > 0) {
                                ssize_t wr = write(fd, slot->data, slot->len);
                                (void)wr;
                                for (uint32_t bi = 0; bi < slot->len; bi++) {
                                    if (slot->data[bi] == '\0') is_text = 0;
                                }
                                md5_update(md5_ctx, slot->data, slot->len);
                            }
                            slot->present = 0;
                        }
                        next_write++;
                    }
                    break;
                }
            }
        }

        /* Ghi dia chunk theo thu tu tuan tu */
        while (next_write < expected && now_ms() >= next_drain_time) {
            chunk_slot_t *slot = &slots[next_write % B];
            if (slot->present && slot->seq == next_write) {
                if (slot->len > 0) {
                    ssize_t wr = write(fd, slot->data, slot->len);
                    (void)wr;
                    for (uint32_t bi = 0; bi < slot->len; bi++) {
                        if (slot->data[bi] == '\0') is_text = 0;
                    }
                    md5_update(md5_ctx, slot->data, slot->len);
                }
                slot->present = 0;
            }
            uint16_t old_wnd = (uint16_t)(next_write + B - expected);
            next_write++;
            uint16_t new_wnd = (uint16_t)(next_write + B - expected);

            /* Khi wnd cu == 0 va duoc mo lai, gui ngay ACK cap nhat cua so */
            if (old_wnd == 0 && new_wnd > 0) {
                if (chance(ack_loss)) {
                    acks_dropped++;
                } else {
                    send_frame(sock, T_ACK, new_wnd, expected, NULL, 0);
                    acks_sent++;
                }
            }
            if (drain_ms > 0) {
                next_drain_time = now_ms() + drain_ms;
                break;
            }
        }
    }

    close(fd);

    char md5_hex[33];
    md5_final_hex(md5_ctx, md5_hex);

    send_frame(sock, T_FMD5, 0, 0, md5_hex, 32);

    printf("[%s:%d] Received file: \"%s\"\n", cli_ip, cli_port, filename);
    printf("    Saved at     : %s\n", target_path);
    printf("    File size    : %llu bytes\n", (unsigned long long)file_size);

    if (file_size > 0 && is_text && file_size <= 65536) {
        printf("----------------------- FILE CONTENT -----------------------\n");
        FILE *rf = fopen(target_path, "rb");
        if (rf) {
            char cbuf[512];
            size_t nr;
            char last_c = '\n';
            while ((nr = fread(cbuf, 1, sizeof(cbuf), rf)) > 0) {
                fwrite(cbuf, 1, nr, stdout);
                last_c = cbuf[nr - 1];
            }
            if (last_c != '\n') {
                putchar('\n');
            }
            fclose(rf);
        }
        printf("------------------------ END CONTENT -----------------------\n");
    }

    printf("    MD5          : %s\n", md5_hex);
    printf("    Chunks       : %u total, %llu duplicate, %llu out-of-order, %llu bad CRC, %llu outside window\n",
           total_chunks, (unsigned long long)dups, (unsigned long long)out_of_order,
           (unsigned long long)bad_crc, (unsigned long long)outside_window);
    printf("    ACKs         : %llu sent, %llu dropped (simulated)\n",
           (unsigned long long)acks_sent, (unsigned long long)acks_dropped);
    printf("    Buffer       : %d chunks, peak %u, zero window advertised %u times\n",
           buf_chunks, peak_buf, zero_wnd_advertised);
    fflush(stdout);

    free(slots);
    return 0;
}

static void serve_client(int sock, const char *cli_ip, int cli_port,
                         int buf_chunks, int drain_ms, int ack_loss)
{
    uint8_t payload[MAX_PAYLOAD + 1];
    frame_hdr_t h;

    while (1) {
        int r = recv_frame(sock, &h, payload);
        if (r == RF_EOF || r == RF_ERR) {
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
            int tr = handle_file_transfer(sock, cli_ip, cli_port, buf_chunks, drain_ms, ack_loss, &h, payload);
            if (tr < 0) {
                break;
            }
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

            srand((unsigned int)(time(NULL) ^ getpid()));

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
