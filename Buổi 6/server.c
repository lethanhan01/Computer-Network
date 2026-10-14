/**
 * @file server.c
 * @brief TCP Server don luong don gian cho HW6: Bam MD5 xau va truyen nhan tep.
 * Hoc phan: IT4062 - Lap trinh mang
 */

#include "protocol.h"

static void handle_client(int conn_sock, const char *cli_ip, int cli_port) {
    char header[BUFFER_SIZE];

    while (1) {
        ssize_t hlen = recv_line(conn_sock, header, sizeof(header));
        if (hlen <= 0) {
            /* Client ngat ket noi hoac co loi */
            break;
        }

        if (strncmp(header, "STR ", 4) == 0) {
            size_t str_len = (size_t)atoll(header + 4);
            char *str_buf = (char *)malloc(str_len + 1);
            if (!str_buf) {
                break;
            }

            ssize_t r = recv_all(conn_sock, str_buf, str_len);
            if (r < (ssize_t)str_len) {
                free(str_buf);
                break;
            }
            str_buf[str_len] = '\0';

            printf("[%s:%d] Received string: \"%s\"\n", cli_ip, cli_port, str_buf);
            fflush(stdout);

            if (!is_alphanumeric_str(str_buf)) {
                printf("    -> Error: String contains non-alphanumeric characters. Error message sent.\n");
                fflush(stdout);

                char err_msg[] = ERR_NON_ALPHANUMERIC "\n";
                send_all(conn_sock, err_msg, strlen(err_msg));
            } else {
                char md5_hex[33];
                char letters[33];
                char digits[33];

                md5_hash_string(str_buf, md5_hex);
                split_letters_and_digits(md5_hex, letters, digits);

                printf("    MD5          : %s\n", md5_hex);
                printf("    Letters      : %s\n", letters);
                printf("    Digits       : %s\n", digits);
                fflush(stdout);

                char letters_line[64];
                char digits_line[64];
                snprintf(letters_line, sizeof(letters_line), "%s\n", letters);
                snprintf(digits_line, sizeof(digits_line), "%s\n", digits);

                /* Gui 2 xau ve cho client bang 2 lan goi send rieng biet */
                send_all(conn_sock, letters_line, strlen(letters_line));
                send_all(conn_sock, digits_line, strlen(digits_line));
            }
            free(str_buf);
        } else if (strncmp(header, "FILE ", 5) == 0) {
            char *p = header + 5;
            char *space = strchr(p, ' ');
            if (!space) {
                char err_msg[] = "Error: Bad FILE header\n";
                send_all(conn_sock, err_msg, strlen(err_msg));
                continue;
            }
            *space = '\0';
            size_t file_size = (size_t)atoll(p);
            const char *orig_name = space + 1;
            while (*orig_name == ' ') orig_name++;
            const char *clean_name = extract_basename(orig_name);

            if (file_size >= MAX_FILE_SIZE) {
                printf("[%s:%d] Rejected file \"%s\": size %zu bytes >= 10MB\n",
                       cli_ip, cli_port, clean_name, file_size);
                fflush(stdout);
                char err_msg[] = "Error: File size must be less than 10MB\n";
                send_all(conn_sock, err_msg, strlen(err_msg));
                continue;
            }

            mkdir(RECEIVED_DIR, 0777);
            char save_path[512];
            snprintf(save_path, sizeof(save_path), "%s/%s_%d_%s",
                     RECEIVED_DIR, cli_ip, cli_port, clean_name);

            FILE *fp = fopen(save_path, "wb");
            if (!fp) {
                char err_msg[] = "Error: Cannot save file on server\n";
                send_all(conn_sock, err_msg, strlen(err_msg));
                continue;
            }

            size_t remaining = file_size;
            char chunk[CHUNK_SIZE];
            int read_err = 0;

            while (remaining > 0) {
                size_t to_read = (remaining < CHUNK_SIZE) ? remaining : CHUNK_SIZE;
                ssize_t n = recv_all(conn_sock, chunk, to_read);
                if (n < (ssize_t)to_read) {
                    read_err = 1;
                    break;
                }
                if (fwrite(chunk, 1, to_read, fp) != to_read) {
                    read_err = 1;
                    break;
                }
                remaining -= to_read;
            }
            fclose(fp);

            if (read_err) {
                printf("[%s:%d] Error receiving file \"%s\"\n", cli_ip, cli_port, clean_name);
                fflush(stdout);
                break;
            }

            char md5_hex[33];
            md5_hash_file(save_path, md5_hex);

            printf("[%s:%d] Received file: \"%s\"\n", cli_ip, cli_port, clean_name);
            printf("    Saved at    : %s\n", save_path);
            printf("    File size   : %zu bytes\n", file_size);
            fflush(stdout);

            if (is_text_file(save_path)) {
                printf("    ----------------------- FILE CONTENT -----------------------\n");
                FILE *read_fp = fopen(save_path, "r");
                if (read_fp) {
                    int last_ch = '\n';
                    int ch;
                    while ((ch = fgetc(read_fp)) != EOF) {
                        putchar(ch);
                        last_ch = ch;
                    }
                    fclose(read_fp);
                    if (last_ch != '\n') {
                        putchar('\n');
                    }
                }
                printf("    ----------------------- END CONTENT ------------------------\n");
                fflush(stdout);
            }

            printf("    MD5         : %s\n", md5_hex);
            fflush(stdout);

            char md5_line[64];
            snprintf(md5_line, sizeof(md5_line), "%s\n", md5_hex);
            send_all(conn_sock, md5_line, strlen(md5_line));
        } else {
            char err_msg[] = "Error: Unknown command\n";
            send_all(conn_sock, err_msg, strlen(err_msg));
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s PortNumber\n", argv[0]);
        return 1;
    }

    int port;
    if (!parse_and_validate_port(argv[1], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[1]);
        fprintf(stderr, "Usage: %s PortNumber\n", argv[0]);
        return 1;
    }

    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock == -1) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in srv_addr;
    memset(&srv_addr, 0, sizeof(srv_addr));
    srv_addr.sin_family      = AF_INET;
    srv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    srv_addr.sin_port        = htons(port);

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

    /* Vong lap don luong tuan tu phuc vu tung client */
    while (1) {
        struct sockaddr_in cli_addr;
        socklen_t addr_len = sizeof(cli_addr);

        int conn_sock = accept(listen_sock, (struct sockaddr *)&cli_addr, &addr_len);
        if (conn_sock == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        char cli_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &cli_addr.sin_addr, cli_ip, sizeof(cli_ip));
        int cli_port = ntohs(cli_addr.sin_port);

        printf("[%s:%d] Client connected.\n", cli_ip, cli_port);
        fflush(stdout);

        handle_client(conn_sock, cli_ip, cli_port);

        printf("[%s:%d] Client disconnected.\n", cli_ip, cli_port);
        fflush(stdout);

        close(conn_sock);
    }

    close(listen_sock);
    return 0;
}
