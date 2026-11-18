/**
 * @file client.c
 * @brief TCP Client voi Menu tuong tac cho HW9: Gui xau MD5 va gui tep.
 * Hoc phan: IT4062 - Lap trinh mang
 */

#include "protocol.h"

static void handle_mode_1(int sock) {
    char input_str[BUFFER_SIZE];

    while (1) {
        printf("Enter string: ");
        fflush(stdout);

        if (fgets(input_str, sizeof(input_str), stdin) == NULL) {
            /* Gap EOF tren stdin */
            break;
        }

        trim_crlf(input_str);
        if (strlen(input_str) == 0) {
            /* Nguoi dung nhan Enter (xau rong) -> quay lai MENU */
            break;
        }

        /* Gui header STR <len>\n kem theo xau */
        char header[128];
        snprintf(header, sizeof(header), "STR %zu\n", strlen(input_str));
        if (send_all(sock, header, strlen(header)) < 0 ||
            send_all(sock, input_str, strlen(input_str)) < 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        /* Nhan phan hoi dong 1 */
        char reply1[BUFFER_SIZE];
        if (recv_line(sock, reply1, sizeof(reply1)) <= 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        if (strncmp(reply1, "Error:", 6) == 0) {
            printf("%s\n", reply1);
            fflush(stdout);
            continue;
        }

        /* Nhan phan hoi dong 2 (digits) */
        char reply2[BUFFER_SIZE];
        if (recv_line(sock, reply2, sizeof(reply2)) <= 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        /* Client tu tinh toan MD5 cuc bo va tach chu/so de doi chieu */
        char local_md5[33];
        char local_letters[33];
        char local_digits[33];

        md5_hash_string(input_str, local_md5);
        split_letters_and_digits(local_md5, local_letters, local_digits);

        int is_match = (strcmp(reply1, local_letters) == 0 &&
                        strcmp(reply2, local_digits) == 0);

        printf("Letters: %s\n", reply1);
        printf("Digits : %s\n", reply2);
        printf("Check  : %s\n", is_match ? "Match" : "Mismatch");
        fflush(stdout);
    }
}

static void handle_mode_2(int sock) {
    char path_buf[BUFFER_SIZE];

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

    /* Kiem tra hop le tap tin phia client */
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

    if (st.st_size >= MAX_FILE_SIZE) {
        printf("Error: File size must be less than 10MB.\n");
        fflush(stdout);
        return;
    }

    const char *base_name = extract_basename(path_buf);
    char local_md5[33];
    if (!md5_hash_file(path_buf, local_md5)) {
        printf("Error: Cannot calculate MD5 of file '%s'.\n", path_buf);
        fflush(stdout);
        return;
    }

    FILE *fp = fopen(path_buf, "rb");
    if (!fp) {
        printf("Error: Cannot open file '%s'.\n", path_buf);
        fflush(stdout);
        return;
    }

    /* Gui header: FILE <size> <name>\n */
    char header[512];
    snprintf(header, sizeof(header), "FILE %lld %s\n", (long long)st.st_size, base_name);
    if (send_all(sock, header, strlen(header)) < 0) {
        fclose(fp);
        printf("Error: Connection lost.\n");
        return;
    }

    /* Doc file theo chunk 8KB va gui len server */
    char chunk[CHUNK_SIZE];
    size_t bytes_read;
    int send_err = 0;

    while ((bytes_read = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (send_all(sock, chunk, bytes_read) < 0) {
            send_err = 1;
            break;
        }
    }
    fclose(fp);

    if (send_err) {
        printf("Error: Failed to send file data.\n");
        return;
    }

    printf("Sent %lld bytes of file '%s' to server.\n", (long long)st.st_size, base_name);
    fflush(stdout);

    /* Nhan ma MD5 tu server */
    char server_md5[BUFFER_SIZE];
    if (recv_line(sock, server_md5, sizeof(server_md5)) <= 0) {
        printf("Error: Connection lost while waiting for MD5.\n");
        return;
    }

    if (strncmp(server_md5, "Error:", 6) == 0) {
        printf("%s\n", server_md5);
        fflush(stdout);
        return;
    }

    printf("MD5: %s\n", server_md5);
    int is_match = (strcmp(server_md5, local_md5) == 0);
    printf("Check: %s\n", is_match ? "Match" : "Mismatch");
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s IPAddress PortNumber\n", argv[0]);
        return 1;
    }

    struct in_addr server_ip;
    if (!parse_and_validate_ip(argv[1], &server_ip)) {
        fprintf(stderr, "Error: Invalid IP address '%s'\n", argv[1]);
        return 1;
    }

    int port;
    if (!parse_and_validate_port(argv[2], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s' (must be 1 - 65535)\n", argv[2]);
        return 1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port   = htons(port);
    server_addr.sin_addr   = server_ip;

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    char choice_buf[128];
    int first_menu = 1;

    while (1) {
        if (!first_menu) {
            printf("\n");
        } else {
            first_menu = 0;
        }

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
