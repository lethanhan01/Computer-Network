#include "protocol.h"

#define STR_HEADER_MAX  128
#define FILE_HEADER_MAX (BUFFER_SIZE + 64)
#define CHOICE_BUF_SIZE 128

/* Xu ly Che do 1: gui lien tuc cac xau toi khi nhap dong rong hoac gap EOF */
static void handle_mode_1(int client_socket) {
    char input_str[BUFFER_SIZE];

    while (1) {
        printf("Enter string: ");
        fflush(stdout);

        if (fgets(input_str, sizeof(input_str), stdin) == NULL) {
            break;
        }

        trim_crlf(input_str);
        size_t input_len = strlen(input_str);
        if (input_len == 0) {
            break;
        }

        /* Dong khung STR <len>\n giup server nhan dien dung ranh gioi xau tren TCP */
        char header[STR_HEADER_MAX];
        snprintf(header, sizeof(header), "STR %zu\n", input_len);
        if (send_all(client_socket, header, strlen(header)) < 0 ||
            send_all(client_socket, input_str, input_len) < 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        char reply_first[BUFFER_SIZE];
        if (recv_line(client_socket, reply_first, sizeof(reply_first)) <= 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        size_t err_prefix_len = sizeof(ERROR_PREFIX) - 1;
        if (strncmp(reply_first, ERROR_PREFIX, err_prefix_len) == 0) {
            printf("%s\n", reply_first);
            fflush(stdout);
            continue;
        }

        char reply_second[BUFFER_SIZE];
        if (recv_line(client_socket, reply_second, sizeof(reply_second)) <= 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        char local_md5[MD5_HEX_LEN];
        char local_letters[MD5_HEX_LEN];
        char local_digits[MD5_HEX_LEN];

        md5_hash_string(input_str, local_md5);
        split_letters_and_digits(local_md5, local_letters, local_digits);

        int is_match = (strcmp(reply_first, local_letters) == 0 &&
                        strcmp(reply_second, local_digits) == 0);

        printf("Letters: %s\n", reply_first);
        printf("Digits : %s\n", reply_second);
        printf("Check  : %s\n", is_match ? "Match" : "Mismatch");
        fflush(stdout);
    }
}

/* Xu ly Che do 2: kiem tra tep cuc bo, gui tung chunk 8KB va doi chieu MD5 */
static void handle_mode_2(int client_socket) {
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

    struct stat file_stat;
    if (stat(path_buf, &file_stat) != 0) {
        printf("Error: File '%s' not found.\n", path_buf);
        fflush(stdout);
        return;
    }

    if (!S_ISREG(file_stat.st_mode)) {
        printf("Error: '%s' is not a regular file.\n", path_buf);
        fflush(stdout);
        return;
    }

    if (file_stat.st_size >= MAX_FILE_SIZE) {
        printf("Error: File size must be less than 10MB.\n");
        fflush(stdout);
        return;
    }

    const char *base_name = extract_basename(path_buf);
    char local_md5[MD5_HEX_LEN];
    if (!md5_hash_file(path_buf, local_md5)) {
        printf("Error: Cannot calculate MD5 of file '%s'.\n", path_buf);
        fflush(stdout);
        return;
    }

    FILE *file_ptr = fopen(path_buf, "rb");
    if (file_ptr == NULL) {
        printf("Error: Cannot open file '%s'.\n", path_buf);
        fflush(stdout);
        return;
    }

    char header[FILE_HEADER_MAX];
    int header_len = snprintf(header, sizeof(header), "FILE %lld %s\n",
                              (long long)file_stat.st_size, base_name);
    if (header_len < 0 || (size_t)header_len >= sizeof(header) ||
        send_all(client_socket, header, (size_t)header_len) < 0) {
        if (fclose(file_ptr) != 0) {
            perror("fclose");
        }
        printf("Error: Connection lost.\n");
        return;
    }

    char chunk_buf[CHUNK_SIZE];
    size_t bytes_read = 0;
    int send_failed = 0;

    while ((bytes_read = fread(chunk_buf, 1,
                               sizeof(chunk_buf), file_ptr)) > 0) {
        if (send_all(client_socket, chunk_buf, bytes_read) < 0) {
            send_failed = 1;
            break;
        }
    }
    if (fclose(file_ptr) != 0) {
        perror("fclose");
    }

    if (send_failed) {
        printf("Error: Failed to send file data.\n");
        return;
    }

    printf("Sent %lld bytes of file '%s' to server.\n",
           (long long)file_stat.st_size, base_name);
    fflush(stdout);

    char server_md5[BUFFER_SIZE];
    if (recv_line(client_socket, server_md5, sizeof(server_md5)) <= 0) {
        printf("Error: Connection lost while waiting for MD5.\n");
        return;
    }

    size_t err_prefix_len = sizeof(ERROR_PREFIX) - 1;
    if (strncmp(server_md5, ERROR_PREFIX, err_prefix_len) == 0) {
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

    int server_port = 0;
    if (!parse_and_validate_port(argv[2], &server_port)) {
        fprintf(stderr,
                "Error: Invalid port number '%s' (must be 1 - 65535)\n",
                argv[2]);
        return 1;
    }

    int client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);
    server_addr.sin_addr = server_ip;

    if (connect(client_socket, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0) {
        perror("connect");
        if (close(client_socket) < 0) {
            perror("close");
        }
        return 1;
    }

    char choice_buf[CHOICE_BUF_SIZE];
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

        /* Thoat sach khi gap EOF (Ctrl+D hoac redirect input file) */
        if (fgets(choice_buf, sizeof(choice_buf), stdin) == NULL) {
            printf("Connection closed. Goodbye!\n");
            break;
        }

        trim_crlf(choice_buf);
        if (strlen(choice_buf) == 0) {
            continue;
        }

        if (strcmp(choice_buf, "1") == 0) {
            handle_mode_1(client_socket);
        } else if (strcmp(choice_buf, "2") == 0) {
            handle_mode_2(client_socket);
        } else if (strcmp(choice_buf, "3") == 0) {
            printf("Connection closed. Goodbye!\n");
            break;
        } else {
            printf("Invalid choice. Please choose 1, 2, or 3.\n");
            fflush(stdout);
        }
    }

    if (close(client_socket) < 0) {
        perror("close");
    }
    return 0;
}
