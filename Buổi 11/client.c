#include "protocol.h"

#define HEADER_BUF_SIZE (BUFFER_SIZE + 64)
#define CHOICE_BUF_SIZE 64

static ssize_t send_all(int socket_fd, const void *buffer, size_t length) {
    size_t total_sent = 0;
    const char *byte_ptr = (const char *)buffer;

    while (total_sent < length) {
        ssize_t bytes_sent = send(socket_fd, byte_ptr + total_sent,
                                  length - total_sent, 0);
        if (bytes_sent <= 0) {
            if (bytes_sent < 0 && errno == EINTR) {
                continue;
            }
            return -1;
        }
        total_sent += (size_t)bytes_sent;
    }
    return (ssize_t)total_sent;
}

static ssize_t recv_line(int socket_fd, char *buffer, size_t max_length) {
    size_t char_count = 0;
    size_t total_bytes = 0;
    char current_char = '\0';

    while (char_count + 1 < max_length) {
        ssize_t bytes_received = recv(socket_fd, &current_char, 1, 0);
        if (bytes_received <= 0) {
            if (bytes_received < 0 && errno == EINTR) {
                continue;
            }
            /* Chi bao EOF/loi khi chua doc duoc byte nao cua dong hien tai */
            if (total_bytes == 0) {
                return bytes_received;
            }
            return (ssize_t)total_bytes;
        }
        total_bytes++;
        if (current_char == '\n') {
            break;
        }
        if (current_char != '\r') {
            buffer[char_count] = current_char;
            char_count++;
        }
    }
    buffer[char_count] = '\0';
    return (ssize_t)total_bytes;
}

static void handle_mode_1(int client_socket) {
    char input_str[BUFFER_SIZE];

    while (1) {
        printf("Enter string: ");
        if (fgets(input_str, sizeof(input_str), stdin) == NULL) {
            break;
        }
        trim_crlf(input_str);
        size_t input_len = strlen(input_str);
        if (input_len == 0) {
            break;
        }

        char header[CHOICE_BUF_SIZE];
        int header_len = snprintf(header, sizeof(header),
                                  "STR %zu\n", input_len);
        if (header_len < 0 || (size_t)header_len >= sizeof(header)) {
            printf("Error: Header too long.\n");
            break;
        }
        if (send_all(client_socket, header, (size_t)header_len) < 0) {
            printf("Error: Connection lost.\n");
            break;
        }
        if (send_all(client_socket, input_str, input_len) < 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        char reply_first[BUFFER_SIZE];
        if (recv_line(client_socket, reply_first, sizeof(reply_first)) <= 0) {
            printf("Error: Connection lost.\n");
            break;
        }
        if (strncmp(reply_first, ERROR_PREFIX, sizeof(ERROR_PREFIX) - 1) == 0) {
            printf("%s\n", reply_first);
            continue;
        }

        char reply_second[BUFFER_SIZE];
        if (recv_line(client_socket, reply_second,
                      sizeof(reply_second)) <= 0) {
            printf("Error: Connection lost.\n");
            break;
        }

        char local_md5[MD5_HEX_LEN];
        char local_letters[MD5_HEX_LEN];
        char local_digits[MD5_HEX_LEN];
        md5_hash_string(input_str, local_md5);
        split_letters_and_digits(local_md5, local_letters, local_digits);

        const char *check_status = "Mismatch";
        if (strcmp(reply_first, local_letters) == 0 &&
            strcmp(reply_second, local_digits) == 0) {
            check_status = "Match";
        }
        printf("Letters: %s\nDigits : %s\nCheck: %s\n",
               reply_first, reply_second, check_status);
    }
}

static void handle_mode_2(int client_socket) {
    char path_buf[BUFFER_SIZE];

    printf("Enter file path: ");
    if (fgets(path_buf, sizeof(path_buf), stdin) == NULL) {
        return;
    }
    trim_crlf(path_buf);
    if (path_buf[0] == '\0') {
        return;
    }

    struct stat file_stat;
    memset(&file_stat, 0, sizeof(file_stat));
    if (stat(path_buf, &file_stat) != 0) {
        printf("Error: Invalid file '%s' (must exist and be < 10MB).\n",
               path_buf);
        return;
    }
    if (!S_ISREG(file_stat.st_mode) || file_stat.st_size >= MAX_FILE_SIZE) {
        printf("Error: Invalid file '%s' (must exist and be < 10MB).\n",
               path_buf);
        return;
    }

    char local_md5[MD5_HEX_LEN];
    FILE *file_ptr = fopen(path_buf, "rb");
    if (file_ptr == NULL) {
        printf("Error: Cannot read or hash file '%s'.\n", path_buf);
        return;
    }
    if (!md5_hash_file(path_buf, local_md5)) {
        fclose(file_ptr);
        printf("Error: Cannot read or hash file '%s'.\n", path_buf);
        return;
    }

    const char *base_name = extract_basename(path_buf);
    char header[HEADER_BUF_SIZE];
    int header_len = snprintf(header, sizeof(header), "FILE %lld %s\n",
                              (long long)file_stat.st_size, base_name);
    if (header_len < 0 || (size_t)header_len >= sizeof(header)) {
        fclose(file_ptr);
        printf("Error: Connection lost.\n");
        return;
    }
    if (send_all(client_socket, header, (size_t)header_len) < 0) {
        fclose(file_ptr);
        printf("Error: Connection lost.\n");
        return;
    }

    char chunk_buf[CHUNK_SIZE];
    int send_failed = 0;
    while (1) {
        size_t bytes_read = fread(chunk_buf, 1, sizeof(chunk_buf), file_ptr);
        if (bytes_read == 0) {
            break;
        }
        if (send_all(client_socket, chunk_buf, bytes_read) < 0) {
            send_failed = 1;
            break;
        }
    }
    fclose(file_ptr);
    if (send_failed) {
        printf("Error: Failed to send file data.\n");
        return;
    }

    char server_md5[BUFFER_SIZE];
    if (recv_line(client_socket, server_md5, sizeof(server_md5)) <= 0) {
        printf("Error: Connection lost while waiting for MD5.\n");
        return;
    }
    if (strncmp(server_md5, ERROR_PREFIX, sizeof(ERROR_PREFIX) - 1) == 0) {
        printf("%s\n", server_md5);
        return;
    }
    const char *check_status = "Mismatch";
    if (strcmp(server_md5, local_md5) == 0) {
        check_status = "Match";
    }
    printf("MD5: %s\nCheck: %s\n", server_md5, check_status);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s IPAddress PortNumber\n", argv[0]);
        return EXIT_FAILURE;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    if (inet_pton(AF_INET, argv[1], &server_addr.sin_addr) != 1) {
        fprintf(stderr, "Error: Invalid IP address '%s'\n", argv[1]);
        return EXIT_FAILURE;
    }

    long server_port = 0;
    if (!parse_long_range(argv[2], MIN_PORT, MAX_PORT, &server_port)) {
        fprintf(stderr, "Error: Invalid port '%s' (1 - 65535)\n", argv[2]);
        return EXIT_FAILURE;
    }
    server_addr.sin_port = htons((uint16_t)server_port);

    int client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    if (connect(client_socket, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0) {
        perror("connect");
        close(client_socket);
        return EXIT_FAILURE;
    }

    /* Tat dem stdout de prompt/ket qua xuat ngay khong can fflush lap lai */
    setvbuf(stdout, NULL, _IONBF, 0);

    char choice_buf[CHOICE_BUF_SIZE];
    while (1) {
        printf("\nMENU\n-----------------------------------\n"
               "1. Send any string\n2. Send file content\n3. Exit\n"
               "Your choice: ");
        if (fgets(choice_buf, sizeof(choice_buf), stdin) == NULL) {
            break;
        }
        trim_crlf(choice_buf);
        if (strcmp(choice_buf, "1") == 0) {
            handle_mode_1(client_socket);
        } else if (strcmp(choice_buf, "2") == 0) {
            handle_mode_2(client_socket);
        } else if (strcmp(choice_buf, "3") == 0) {
            break;
        } else if (choice_buf[0] != '\0') {
            printf("Invalid choice. Please choose 1, 2, or 3.\n");
        }
    }

    if (close(client_socket) < 0) {
        perror("close");
    }
    return EXIT_SUCCESS;
}
