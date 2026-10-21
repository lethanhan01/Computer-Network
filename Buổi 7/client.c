#define _GNU_SOURCE
#include "proto.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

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

static void trim_crlf(char *str)
{
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}

static const char *extract_basename(const char *filepath)
{
    if (!filepath) return "";
    const char *slash = strrchr(filepath, '/');
    const char *backslash = strrchr(filepath, '\\');
    const char *base = filepath;
    if (slash && slash >= base) base = slash + 1;
    if (backslash && backslash >= base) base = backslash + 1;
    return base;
}

static void handle_mode_1(int sock)
{
    char input_str[MAX_STR + 64];

    while (1) {
        printf("Enter string: ");
        fflush(stdout);

        if (fgets(input_str, sizeof(input_str), stdin) == NULL) {
            break;
        }

        trim_crlf(input_str);
        if (strlen(input_str) == 0) {
            /* Nhan Enter rong -> quay lai Menu */
            break;
        }

        if (strlen(input_str) > MAX_STR) {
            printf("Error: String too long (max 1024 characters)\n");
            fflush(stdout);
            continue;
        }

        /* Gui khung T_STR */
        if (send_frame(sock, T_STR, 0, 0, input_str, (uint32_t)strlen(input_str)) < 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        /* Nhan phan hoi dau tien */
        frame_hdr_t h1;
        uint8_t p1[MAX_PAYLOAD + 1];
        int r1 = recv_frame(sock, &h1, p1);
        if (r1 != RF_OK) {
            printf("Error: Connection lost.\n");
            break;
        }

        if (h1.type == T_ERR) {
            p1[h1.len] = '\0';
            printf("%s\n", (char *)p1);
            fflush(stdout);
            continue;
        }

        if (h1.type == T_LETTERS) {
            p1[h1.len] = '\0';

            /* Nhan tiep khung T_DIGITS */
            frame_hdr_t h2;
            uint8_t p2[MAX_PAYLOAD + 1];
            int r2 = recv_frame(sock, &h2, p2);
            if (r2 != RF_OK || h2.type != T_DIGITS) {
                printf("Error: Connection lost.\n");
                break;
            }
            p2[h2.len] = '\0';

            char local_md5[33];
            char local_letters[33];
            char local_digits[33];
            md5_buf_hex(input_str, strlen(input_str), local_md5);
            split_md5(local_md5, local_letters, local_digits);

            int is_match = (strcmp((char *)p1, local_letters) == 0 &&
                            strcmp((char *)p2, local_digits) == 0);

            printf("Letters: %s\n", (char *)p1);
            printf("Digits : %s\n", (char *)p2);
            printf("Check  : %s\n", is_match ? "Match" : "Mismatch");
            fflush(stdout);
        }
    }
}

static void send_chunk(int sock, int fd, uint32_t chunk_idx, uint64_t file_size,
                       int loss_pct, int corrupt_pct,
                       uint64_t *transmissions, uint64_t *faults_dropped, uint64_t *faults_corrupted)
{
    (*transmissions)++;
    if (chance(loss_pct)) {
        (*faults_dropped)++;
        /* Bo qua khong goi send */
        return;
    }

    uint8_t payload[CHUNK_SIZE];
    off_t offset = (off_t)chunk_idx * CHUNK_SIZE;
    size_t chunk_len = CHUNK_SIZE;
    if (offset + (off_t)chunk_len > (off_t)file_size) {
        chunk_len = (size_t)(file_size - offset);
    }

    if (chunk_len > 0) {
        ssize_t r = pread(fd, payload, chunk_len, offset);
        if (r < 0) {
            perror("pread");
            return;
        }
    }

    uint8_t frame_buf[HDR_LEN + MAX_PAYLOAD];
    size_t total_len = build_frame(frame_buf, T_DATA, 0, chunk_idx, payload, (uint32_t)chunk_len);

    if (chance(corrupt_pct) && chunk_len > 0) {
        (*faults_corrupted)++;
        /* Lam hong 1 byte payload sau khi da tinh CRC */
        frame_buf[HDR_LEN] ^= 0xFF;
    }

    send_all(sock, frame_buf, total_len);
}

static void handle_mode_2(int sock, int loss_pct, int corrupt_pct)
{
    char path_buf[1024];

    printf("Enter file path: ");
    fflush(stdout);

    if (fgets(path_buf, sizeof(path_buf), stdin) == NULL) {
        return;
    }

    trim_crlf(path_buf);
    if (strlen(path_buf) == 0) {
        printf("Empty path, returning to menu.\n");
        fflush(stdout);
        return;
    }

    struct stat st;
    if (stat(path_buf, &st) != 0) {
        printf("Error: File '%s' not found.\n", path_buf);
        fflush(stdout);
        return;
    }

    if (!S_ISREG(st.st_mode)) {
        printf("Error: '%s' is not a regular file.\n", path_buf);
        fflush(stdout);
        return;
    }

    const char *base_name = extract_basename(path_buf);

    int fd = open(path_buf, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return;
    }

    char local_md5[33];
    if (md5_fd_hex(fd, local_md5) < 0) {
        perror("md5_fd_hex");
        close(fd);
        return;
    }

    uint64_t file_size = (uint64_t)st.st_size;
    uint32_t total_chunks = (file_size + CHUNK_SIZE - 1) / CHUNK_SIZE;

    printf("Sending '%s' (%llu bytes, %u chunks of %d bytes)...\n",
           base_name, (unsigned long long)file_size, total_chunks, CHUNK_SIZE);
    fflush(stdout);

    /* Gui T_FBEGIN: 8 byte file_size + filename */
    uint8_t fbegin_payload[8 + MAX_NAME + 1];
    put64(fbegin_payload, file_size);
    size_t name_len = strlen(base_name);
    if (name_len > MAX_NAME) name_len = MAX_NAME;
    memcpy(fbegin_payload + 8, base_name, name_len);

    if (send_frame(sock, T_FBEGIN, 0, 0, fbegin_payload, (uint32_t)(8 + name_len)) < 0) {
        printf("Error: Connection lost.\n");
        close(fd);
        return;
    }

    /* Cho phan hoi ACK ban dau hoac ERR tu server (timeout 5s) */
    struct pollfd init_pfd;
    init_pfd.fd = sock;
    init_pfd.events = POLLIN;
    init_pfd.revents = 0;

    int init_pr = poll(&init_pfd, 1, 5000);
    if (init_pr <= 0) {
        printf("Error: Connection lost or timeout waiting for server.\n");
        close(fd);
        return;
    }

    frame_hdr_t init_h;
    uint8_t init_p[MAX_PAYLOAD + 1];
    int init_rf = recv_frame(sock, &init_h, init_p);
    if (init_rf != RF_OK) {
        printf("Error: Connection lost.\n");
        close(fd);
        return;
    }

    if (init_h.type == T_ERR) {
        init_p[init_h.len] = '\0';
        printf("%s\n", (char *)init_p);
        fflush(stdout);
        close(fd);
        return;
    }

    if (init_h.type != T_ACK) {
        printf("Error: Unexpected response from server.\n");
        close(fd);
        return;
    }

    uint32_t edge = init_h.seq + init_h.wnd;

    /* Khoi tao trang thai cua so truot */
    uint32_t base = 0;
    uint32_t next = 0;
    uint32_t rto_ms = RTO_INIT_MS;
    long long timer_deadline = 0;
    int timer_running = 0;
    uint32_t dup_ack_count = 0;
    long long persist_deadline = 0;

    uint64_t transmissions = 0;
    uint64_t retx_timeout = 0;
    uint64_t retx_fast = 0;
    uint64_t faults_dropped = 0;
    uint64_t faults_corrupted = 0;
    uint64_t zero_window_probes = 0;
    long long start_time = now_ms();

    while (base < total_chunks) {
        /* 1. Gui chunk moi neu cua so cho phep */
        while (next < total_chunks && next < edge && next < base + MAX_INFLIGHT) {
            send_chunk(sock, fd, next, file_size, loss_pct, corrupt_pct,
                       &transmissions, &faults_dropped, &faults_corrupted);
            if (!timer_running) {
                timer_running = 1;
                timer_deadline = now_ms() + rto_ms;
            }
            next++;
        }

        /* 2. Kiem tra Zero-Window */
        if (base < total_chunks && edge <= base) {
            if (persist_deadline == 0) {
                persist_deadline = now_ms() + PERSIST_MS;
            }
        } else {
            persist_deadline = 0;
        }

        /* 3. Tinh poll_timeout */
        int poll_timeout = 1000;
        long long now = now_ms();
        long long earliest = 0;

        if (timer_running) {
            earliest = timer_deadline;
        }
        if (persist_deadline > 0) {
            if (earliest == 0 || persist_deadline < earliest) {
                earliest = persist_deadline;
            }
        }

        if (earliest > 0) {
            long long diff = earliest - now;
            if (diff < 0) diff = 0;
            if (diff > 10000) diff = 10000;
            poll_timeout = (int)diff;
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

        /* 4. Xu ly doc tu socket */
        if (pr > 0 && (pfd.revents & POLLIN)) {
            frame_hdr_t ack_h;
            uint8_t ack_p[MAX_PAYLOAD + 1];
            int rf = recv_frame(sock, &ack_h, ack_p);
            if (rf == RF_EOF || rf == RF_ERR) {
                printf("Error: Connection lost.\n");
                break;
            }
            if (rf == RF_OK && ack_h.type == T_ACK) {
                if (ack_h.seq > base) {
                    base = ack_h.seq;
                    edge = ack_h.seq + ack_h.wnd;
                    dup_ack_count = 0;
                    rto_ms = RTO_INIT_MS;
                    if (base < next) {
                        timer_deadline = now_ms() + rto_ms;
                    } else {
                        timer_running = 0;
                    }
                    if (ack_h.wnd > 0) {
                        persist_deadline = 0;
                    }
                } else if (ack_h.seq == base) {
                    edge = ack_h.seq + ack_h.wnd;
                    dup_ack_count++;
                    if (dup_ack_count == 3) {
                        /* Fast Retransmit khi nhan 3 ACK trung */
                        retx_fast++;
                        send_chunk(sock, fd, base, file_size, loss_pct, corrupt_pct,
                                   &transmissions, &faults_dropped, &faults_corrupted);
                        rto_ms = RTO_INIT_MS;
                        timer_deadline = now_ms() + rto_ms;
                        timer_running = 1;
                    }
                }
            }
        }

        /* 5. Xu ly timeout bo hen gio RTO */
        if (timer_running && now_ms() >= timer_deadline) {
            retx_timeout++;
            send_chunk(sock, fd, base, file_size, loss_pct, corrupt_pct,
                       &transmissions, &faults_dropped, &faults_corrupted);
            rto_ms = rto_ms * 2;
            if (rto_ms > RTO_MAX_MS) {
                rto_ms = RTO_MAX_MS;
            }
            timer_deadline = now_ms() + rto_ms;
        }

        /* 6. Xu ly Zero-Window Persist Timer */
        if (persist_deadline > 0 && now_ms() >= persist_deadline) {
            zero_window_probes++;
            send_frame(sock, T_PROBE, 0, 0, NULL, 0);
            persist_deadline = now_ms() + PERSIST_MS;
        }
    }

    if (base < total_chunks) {
        close(fd);
        return;
    }

    /* Gui T_FEND */
    send_frame(sock, T_FEND, 0, total_chunks, NULL, 0);

    /* Cho khung T_FMD5 */
    struct pollfd fmd5_pfd;
    fmd5_pfd.fd = sock;
    fmd5_pfd.events = POLLIN;
    fmd5_pfd.revents = 0;

    int md5_pr = poll(&fmd5_pfd, 1, 5000);
    if (md5_pr <= 0) {
        printf("Error: Timeout waiting for MD5 from server.\n");
        close(fd);
        return;
    }

    frame_hdr_t md5_h;
    uint8_t md5_p[MAX_PAYLOAD + 1];
    int md5_rf = recv_frame(sock, &md5_h, md5_p);
    if (md5_rf != RF_OK || md5_h.type != T_FMD5) {
        printf("Error: Connection lost or invalid response from server.\n");
        close(fd);
        return;
    }
    md5_p[md5_h.len] = '\0';

    int is_match = (strcasecmp((char *)md5_p, local_md5) == 0);

    long long end_time = now_ms();
    double elapsed_s = (double)(end_time - start_time) / 1000.0;
    double throughput_mb = 0.0;
    if (elapsed_s > 0.0001) {
        throughput_mb = ((double)file_size / (1024.0 * 1024.0)) / elapsed_s;
    }

    printf("Sent %llu bytes of file '%s' to server.\n", (unsigned long long)file_size, base_name);
    printf("MD5: %s\n", (char *)md5_p);
    printf("Check: %s\n", is_match ? "Match" : "Mismatch");
    printf("--- Transfer statistics ---\n");
    printf("Chunks            : %u\n", total_chunks);
    printf("Transmissions     : %llu (retransmitted %llu: %llu timeout, %llu fast retransmit)\n",
           (unsigned long long)transmissions,
           (unsigned long long)(retx_timeout + retx_fast),
           (unsigned long long)retx_timeout,
           (unsigned long long)retx_fast);
    printf("Simulated faults  : %llu dropped, %llu corrupted\n",
           (unsigned long long)faults_dropped,
           (unsigned long long)faults_corrupted);
    printf("Zero-window probes: %llu\n", (unsigned long long)zero_window_probes);
    printf("Elapsed           : %.2f s\n", elapsed_s);
    printf("Throughput        : %.2f MB/s\n", throughput_mb);
    fflush(stdout);

    close(fd);
}

int main(int argc, char *argv[])
{
    if (argc < 3) {
        fprintf(stderr, "Usage: %s IPAddress PortNumber [Loss%%] [Corrupt%%]\n", argv[0]);
        return 1;
    }

    struct in_addr server_ip;
    if (inet_pton(AF_INET, argv[1], &server_ip) <= 0) {
        fprintf(stderr, "Error: Invalid IP address '%s'\n", argv[1]);
        return 1;
    }

    int port = 0;
    if (!parse_int(argv[2], &port) || port < 1 || port > 65535) {
        fprintf(stderr, "Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[2]);
        return 1;
    }

    int loss_pct = 0;
    if (argc >= 4) {
        if (!parse_int(argv[3], &loss_pct) || loss_pct < 0 || loss_pct > 90) {
            fprintf(stderr, "Error: Loss%% must be 0 - 90\n");
            return 1;
        }
    }

    int corrupt_pct = 0;
    if (argc >= 5) {
        if (!parse_int(argv[4], &corrupt_pct) || corrupt_pct < 0 || corrupt_pct > 90) {
            fprintf(stderr, "Error: Corrupt%% must be 0 - 90\n");
            return 1;
        }
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    srand((unsigned int)(time(NULL) ^ getpid()));

    int nodelay = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port   = htons((uint16_t)port);
    server_addr.sin_addr   = server_ip;

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    char choice_buf[128];

    while (1) {
        printf("MENU\n");
        printf("-----------------------------------\n");
        printf("1. Send any string\n");
        printf("2. Send file content\n");
        printf("3. Exit\n");
        printf("Your choice: ");
        fflush(stdout);

        if (fgets(choice_buf, sizeof(choice_buf), stdin) == NULL) {
            /* Gap EOF (vi du chuyen huong file hoac Ctrl+D) */
            printf("Connection closed. Goodbye!\n");
            break;
        }

        trim_crlf(choice_buf);
        if (strlen(choice_buf) == 0) {
            continue;
        }

        if (strcmp(choice_buf, "1") == 0) {
            handle_mode_1(sock);
        } else if (strcmp(choice_buf, "2") == 0) {
            handle_mode_2(sock, loss_pct, corrupt_pct);
        } else if (strcmp(choice_buf, "3") == 0) {
            printf("Connection closed. Goodbye!\n");
            break;
        } else {
            printf("Invalid choice. Please choose 1, 2, or 3.\n");
            fflush(stdout);
        }
    }

    close(sock);
    return 0;
}
