#define _GNU_SOURCE
#include "proto.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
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

static void handle_mode_2(int sock)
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
    (void)base_name;
    (void)sock;

    /* Placeholder cho Che do 2 (se hoan thien o buoc Sliding Window) */
    printf("Sending '%s' (%lld bytes)...\n", base_name, (long long)st.st_size);
    fflush(stdout);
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

    (void)loss_pct;
    (void)corrupt_pct;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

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
            handle_mode_2(sock);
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
