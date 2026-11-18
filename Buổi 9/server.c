#include <fcntl.h>
#include <signal.h>
#include <sys/select.h>
#include "protocol.h"

#define MAX_CLIENTS         (FD_SETSIZE - 4)
#define LISTEN_BACKLOG      256
#define INBUF_INIT_CAP      8192
#define OUTBUF_INIT_CAP     1024
#define MAX_HEADER_LEN      4096
#define MAX_STR_LEN         (MAX_STR_CMD_BUF - 64)
#define FILE_PATH_MAX       512
#define PERM_DIR            0755

#define CMD_STR_PREFIX      "STR "
#define CMD_STR_PREFIX_LEN  4
#define CMD_FILE_PREFIX     "FILE "
#define CMD_FILE_PREFIX_LEN 5

#define ERR_INVALID_CMD     "Error: Invalid command"
#define ERR_INVALID_HEADER  "Error: Invalid request header"
#define ERR_HEADER_TOO_LONG "Error: Header too long"
#define ERR_STR_TOO_LONG    "Error: String exceeds maximum length"
#define ERR_MAX_FILE_SIZE   "Error: File size must be less than 10MB."
#define ERR_FILE_OPEN       "Error: Cannot create destination file on server"
#define ERR_FILE_WRITE      "Error: Failed to write file data on server"
#define ERR_HASH_FAILED     "Error: Cannot calculate MD5 on server"

typedef enum {
    STATE_HEADER = 0,   /* Dang doc dong lenh ket thuc bang '\n' */
    STATE_STR_BODY,     /* Dang doc du body_need byte cho lenh STR */
    STATE_FILE_BODY     /* Dang doc du body_need byte cho lenh FILE */
} conn_state_t;

typedef struct {
    int socket_fd;                  /* -1 neu slot dang trong */
    char client_ip[INET_ADDRSTRLEN];
    int client_port;
    conn_state_t state;

    /* Input buffer rieng tung client de xu ly phan manh / gop lenh */
    char *in_buf;
    size_t in_len;
    size_t in_cap;

    /* Trang thai xu ly lenh STR / FILE dang do */
    size_t body_need;
    size_t body_got;
    FILE *file_ptr;
    char file_path[FILE_PATH_MAX];
    char file_name[SAFE_FILENAME_MAX];

    /* Output buffer rieng de gui non-blocking va xa het truoc khi dong */
    char *out_buf;
    size_t out_len;
    size_t out_sent;
    size_t out_cap;
    int closing;
} conn_t;

/* Bat buoc non-blocking de mot client cham khong lam treo vong select() */
static int set_nonblocking(int socket_fd) {
    int flags = fcntl(socket_fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK);
}

static void conn_init(conn_t *conn) {
    memset(conn, 0, sizeof(*conn));
    conn->socket_fd = -1;
    conn->state = STATE_HEADER;
}

static void conn_close(conn_t *conn) {
    if (conn->socket_fd < 0) {
        return;
    }

    printf("[%s:%d] Client disconnected.\n",
           conn->client_ip, conn->client_port);
    fflush(stdout);

    if (close(conn->socket_fd) < 0) {
        perror("close");
    }

    if (conn->file_ptr != NULL) {
        if (fclose(conn->file_ptr) != 0) {
            perror("fclose");
        }
        /* Xoa tep luu do dang neu client ngat ket noi truoc khi gui du byte */
        if (conn->state == STATE_FILE_BODY &&
            conn->body_got < conn->body_need &&
            conn->file_path[0] != '\0') {
            remove(conn->file_path);
        }
    }

    free(conn->in_buf);
    free(conn->out_buf);
    conn_init(conn);
}

static int queue_output(conn_t *conn, const char *data, size_t data_len) {
    if (data_len == 0) {
        return 0;
    }

    size_t needed_cap = conn->out_len + data_len;
    if (needed_cap > conn->out_cap) {
        size_t new_cap = (conn->out_cap > 0) ? conn->out_cap : OUTBUF_INIT_CAP;
        while (new_cap < needed_cap) {
            new_cap *= 2;
        }
        char *grown_buf = realloc(conn->out_buf, new_cap);
        if (grown_buf == NULL) {
            return -1;
        }
        conn->out_buf = grown_buf;
        conn->out_cap = new_cap;
    }

    memcpy(conn->out_buf + conn->out_len, data, data_len);
    conn->out_len += data_len;
    return 0;
}

static int queue_line(conn_t *conn, const char *line) {
    size_t line_len = strlen(line);
    if (queue_output(conn, line, line_len) < 0 ||
        queue_output(conn, "\n", 1) < 0) {
        return -1;
    }
    return 0;
}

/* Xep thong bao loi vao out_buf va cho xa het truoc khi dong socket */
static void queue_error_and_close(conn_t *conn, const char *error_msg) {
    if (queue_line(conn, error_msg) < 0) {
        conn_close(conn);
        return;
    }
    conn->closing = 1;
}

static void consume_inbuf(conn_t *conn, size_t consumed_len) {
    if (consumed_len >= conn->in_len) {
        conn->in_len = 0;
        return;
    }
    memmove(conn->in_buf, conn->in_buf + consumed_len,
            conn->in_len - consumed_len);
    conn->in_len -= consumed_len;
}

static int parse_non_negative_long(const char *text, long *out_value) {
    if (text == NULL || !isdigit((unsigned char)*text)) {
        return 0;
    }
    char *end_ptr = NULL;
    errno = 0;
    long parsed_val = strtol(text, &end_ptr, 10);
    if (errno != 0 || end_ptr == text || *end_ptr != '\0' || parsed_val < 0) {
        return 0;
    }
    *out_value = parsed_val;
    return 1;
}

/* Dong tep, in thong tin (kem noi dung neu la text) va gui MD5 ve client */
static void finalize_file_request(conn_t *conn) {
    if (conn->file_ptr != NULL) {
        if (fclose(conn->file_ptr) != 0) {
            perror("fclose");
        }
        conn->file_ptr = NULL;
    }

    char md5_hex[MD5_HEX_LEN];
    if (!md5_hash_file(conn->file_path, md5_hex)) {
        queue_error_and_close(conn, ERR_HASH_FAILED);
        return;
    }

    printf("[%s:%d] Received file: \"%s\"\n",
           conn->client_ip, conn->client_port, conn->file_name);
    printf("    Saved at     : %s\n", conn->file_path);
    printf("    File size    : %zu bytes\n", conn->body_need);

    if (is_text_file(conn->file_path)) {
        FILE *read_ptr = fopen(conn->file_path, "rb");
        if (read_ptr != NULL) {
            printf("    ----------------------- FILE CONTENT "
                   "-----------------------\n");
            char read_buf[CHUNK_SIZE];
            size_t bytes_read = 0;
            int last_char = '\n';
            while ((bytes_read = fread(read_buf, 1,
                                       sizeof(read_buf), read_ptr)) > 0) {
                fwrite(read_buf, 1, bytes_read, stdout);
                last_char = (unsigned char)read_buf[bytes_read - 1];
            }
            if (last_char != '\n') {
                putchar('\n');
            }
            printf("    ----------------------- END CONTENT "
                   "------------------------\n");
            if (fclose(read_ptr) != 0) {
                perror("fclose");
            }
        }
    }

    printf("    MD5          : %s\n", md5_hex);
    fflush(stdout);

    if (queue_line(conn, md5_hex) < 0) {
        conn_close(conn);
        return;
    }

    conn->state = STATE_HEADER;
    conn->body_need = 0;
    conn->body_got = 0;
}

static int handle_header_line(conn_t *conn, char *line) {
    /* Bo qua dong trong giua cac yeu cau theo giao thuc HW9 */
    if (line[0] == '\0') {
        return 1;
    }

    if (strncmp(line, CMD_STR_PREFIX, CMD_STR_PREFIX_LEN) == 0) {
        const char *len_str = line + CMD_STR_PREFIX_LEN;
        long str_len = 0;
        if (!parse_non_negative_long(len_str, &str_len)) {
            queue_error_and_close(conn, ERR_INVALID_HEADER);
            return 0;
        }
        if (str_len == 0) {
            if (queue_line(conn, ERR_NON_ALPHANUMERIC) < 0) {
                conn_close(conn);
                return 0;
            }
            return 1;
        }
        if (str_len > MAX_STR_LEN) {
            queue_error_and_close(conn, ERR_STR_TOO_LONG);
            return 0;
        }

        conn->body_need = (size_t)str_len;
        conn->body_got = 0;
        conn->state = STATE_STR_BODY;
        return 1;
    }

    if (strncmp(line, CMD_FILE_PREFIX, CMD_FILE_PREFIX_LEN) == 0) {
        char *size_str = line + CMD_FILE_PREFIX_LEN;
        char *space_ptr = strchr(size_str, ' ');
        if (space_ptr == NULL || space_ptr == size_str) {
            queue_error_and_close(conn, ERR_INVALID_HEADER);
            return 0;
        }
        *space_ptr = '\0';
        const char *raw_name = space_ptr + 1;

        long file_size = 0;
        if (!parse_non_negative_long(size_str, &file_size) ||
            raw_name[0] == '\0') {
            queue_error_and_close(conn, ERR_INVALID_HEADER);
            return 0;
        }
        if (file_size >= MAX_FILE_SIZE) {
            queue_error_and_close(conn, ERR_MAX_FILE_SIZE);
            return 0;
        }

        if (mkdir(RECEIVED_DIR, PERM_DIR) < 0 && errno != EEXIST) {
            perror("mkdir");
            queue_error_and_close(conn, ERR_FILE_OPEN);
            return 0;
        }

        sanitize_filename(raw_name, conn->file_name,
                          sizeof(conn->file_name));
        int path_len = snprintf(conn->file_path, sizeof(conn->file_path),
                                "%s/%s_%d_%s", RECEIVED_DIR, conn->client_ip,
                                conn->client_port, conn->file_name);
        if (path_len < 0 || (size_t)path_len >= sizeof(conn->file_path)) {
            queue_error_and_close(conn, ERR_FILE_OPEN);
            return 0;
        }

        conn->file_ptr = fopen(conn->file_path, "wb");
        if (conn->file_ptr == NULL) {
            perror("fopen");
            queue_error_and_close(conn, ERR_FILE_OPEN);
            return 0;
        }

        conn->body_need = (size_t)file_size;
        conn->body_got = 0;
        if (conn->body_need == 0) {
            finalize_file_request(conn);
            return (conn->socket_fd >= 0 && !conn->closing);
        }

        conn->state = STATE_FILE_BODY;
        return 1;
    }

    queue_error_and_close(conn, ERR_INVALID_CMD);
    return 0;
}

static int handle_str_body(conn_t *conn) {
    char str_buf[MAX_STR_LEN + 1];
    memcpy(str_buf, conn->in_buf, conn->body_need);
    str_buf[conn->body_need] = '\0';

    if (is_alphanumeric_buf(conn->in_buf, conn->body_need)) {
        char md5_hex[MD5_HEX_LEN];
        char letters[MD5_HEX_LEN];
        char digits[MD5_HEX_LEN];

        md5_hash_string(str_buf, md5_hex);
        if (md5_hex[0] == '\0') {
            queue_error_and_close(conn, ERR_HASH_FAILED);
            return 0;
        }
        split_letters_and_digits(md5_hex, letters, digits);

        printf("[%s:%d] Received string: \"%s\"\n",
               conn->client_ip, conn->client_port, str_buf);
        printf("    MD5          : %s\n", md5_hex);
        printf("    Letters      : %s\n", letters);
        printf("    Digits       : %s\n", digits);
        fflush(stdout);

        /* Xep 2 dong phan hoi rieng de client doi chieu Letters va Digits */
        if (queue_line(conn, letters) < 0 || queue_line(conn, digits) < 0) {
            conn_close(conn);
            return 0;
        }
    } else {
        /* Thay byte null xen giua (neu co) de log khong bi cat cut */
        for (size_t i = 0; i < conn->body_need; i++) {
            if (str_buf[i] == '\0') {
                str_buf[i] = '?';
            }
        }
        printf("[%s:%d] Received string: \"%s\"\n",
               conn->client_ip, conn->client_port, str_buf);
        printf("    -> %s. Error message sent.\n", ERR_NON_ALPHANUMERIC);
        fflush(stdout);

        if (queue_line(conn, ERR_NON_ALPHANUMERIC) < 0) {
            conn_close(conn);
            return 0;
        }
    }

    consume_inbuf(conn, conn->body_need);
    conn->state = STATE_HEADER;
    conn->body_need = 0;
    conn->body_got = 0;
    return 1;
}

/* Vong lap state machine xu ly ca truong hop nhieu yeu cau dinh lien nhau */
static void feed_client(conn_t *conn) {
    while (conn->socket_fd >= 0 && !conn->closing) {
        if (conn->state == STATE_HEADER) {
            char *newline_ptr = memchr(conn->in_buf, '\n', conn->in_len);
            if (newline_ptr == NULL) {
                if (conn->in_len >= MAX_HEADER_LEN) {
                    queue_error_and_close(conn, ERR_HEADER_TOO_LONG);
                }
                break;
            }

            size_t line_len = (size_t)(newline_ptr - conn->in_buf);
            if (line_len >= MAX_HEADER_LEN) {
                queue_error_and_close(conn, ERR_HEADER_TOO_LONG);
                break;
            }

            char header_line[MAX_HEADER_LEN];
            memcpy(header_line, conn->in_buf, line_len);
            header_line[line_len] = '\0';
            trim_crlf(header_line);
            consume_inbuf(conn, line_len + 1);

            if (!handle_header_line(conn, header_line)) {
                break;
            }
        } else if (conn->state == STATE_STR_BODY) {
            if (conn->in_len < conn->body_need) {
                break;
            }
            if (!handle_str_body(conn)) {
                break;
            }
        } else if (conn->state == STATE_FILE_BODY) {
            if (conn->in_len == 0) {
                break;
            }
            size_t remaining = conn->body_need - conn->body_got;
            size_t write_len = (conn->in_len < remaining) ? conn->in_len
                                                          : remaining;
            if (fwrite(conn->in_buf, 1, write_len, conn->file_ptr) !=
                write_len) {
                perror("fwrite");
                queue_error_and_close(conn, ERR_FILE_WRITE);
                break;
            }

            conn->body_got += write_len;
            consume_inbuf(conn, write_len);

            if (conn->body_got == conn->body_need) {
                finalize_file_request(conn);
            }
        }
    }
}

/* Drain tat ca ket noi dang cho den EAGAIN de khong sot trong 1 vong select() */
static void accept_new_clients(int listen_socket, conn_t clients[]) {
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_socket = accept(listen_socket,
                                   (struct sockaddr *)&client_addr,
                                   &addr_len);
        if (client_socket < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            perror("accept");
            break;
        }

        if (client_socket >= FD_SETSIZE ||
            set_nonblocking(client_socket) < 0) {
            if (close(client_socket) < 0) {
                perror("close");
            }
            continue;
        }

        int slot_idx = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].socket_fd < 0) {
                slot_idx = i;
                break;
            }
        }
        if (slot_idx < 0) {
            if (close(client_socket) < 0) {
                perror("close");
            }
            continue;
        }

        conn_init(&clients[slot_idx]);
        clients[slot_idx].socket_fd = client_socket;
        inet_ntop(AF_INET, &client_addr.sin_addr,
                  clients[slot_idx].client_ip,
                  sizeof(clients[slot_idx].client_ip));
        clients[slot_idx].client_port = ntohs(client_addr.sin_port);

        printf("[%s:%d] Client connected.\n",
               clients[slot_idx].client_ip, clients[slot_idx].client_port);
        fflush(stdout);
    }
}

static void handle_client_read(conn_t *conn) {
    char recv_buffer[CHUNK_SIZE];
    ssize_t bytes_received = recv(conn->socket_fd, recv_buffer,
                                  sizeof(recv_buffer), 0);

    if (bytes_received == 0) {
        conn_close(conn);
        return;
    }
    if (bytes_received < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            return;
        }
        conn_close(conn);
        return;
    }

    size_t needed_cap = conn->in_len + (size_t)bytes_received;
    if (needed_cap > conn->in_cap) {
        size_t new_cap = (conn->in_cap > 0) ? conn->in_cap : INBUF_INIT_CAP;
        while (new_cap < needed_cap) {
            new_cap *= 2;
        }
        char *grown_buf = realloc(conn->in_buf, new_cap);
        if (grown_buf == NULL) {
            conn_close(conn);
            return;
        }
        conn->in_buf = grown_buf;
        conn->in_cap = new_cap;
    }

    memcpy(conn->in_buf + conn->in_len, recv_buffer, (size_t)bytes_received);
    conn->in_len += (size_t)bytes_received;

    feed_client(conn);
}

/* Xa out_buf va chi dong ket noi sau khi da gui het phan hoi cuoi */
static void handle_client_write(conn_t *conn) {
    if (conn->out_sent < conn->out_len) {
        ssize_t bytes_sent = send(conn->socket_fd,
                                  conn->out_buf + conn->out_sent,
                                  conn->out_len - conn->out_sent, 0);
        if (bytes_sent < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }
            conn_close(conn);
            return;
        }
        conn->out_sent += (size_t)bytes_sent;
    }

    /* Chi dong ket noi sau khi da xa het thong bao loi/phan hoi trong out_buf */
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

    int server_port = 0;
    if (!parse_and_validate_port(argv[1], &server_port)) {
        fprintf(stderr,
                "Error: Invalid port number '%s' (must be 1 - 65535)\n",
                argv[1]);
        fprintf(stderr, "Usage: %s PortNumber\n", argv[0]);
        return 1;
    }

    /* Bo qua SIGPIPE de server khong bi tat khi client dong dot ngot */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }

    int listen_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_socket < 0) {
        perror("socket");
        return 1;
    }

    int reuse_opt = 1;
    if (setsockopt(listen_socket, SOL_SOCKET, SO_REUSEADDR,
                   &reuse_opt, sizeof(reuse_opt)) < 0) {
        perror("setsockopt");
        if (close(listen_socket) < 0) {
            perror("close");
        }
        return 1;
    }

    if (listen_socket >= FD_SETSIZE || set_nonblocking(listen_socket) < 0) {
        perror("set_nonblocking");
        if (close(listen_socket) < 0) {
            perror("close");
        }
        return 1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(server_port);

    if (bind(listen_socket, (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {
        perror("bind");
        if (close(listen_socket) < 0) {
            perror("close");
        }
        return 1;
    }

    if (listen(listen_socket, LISTEN_BACKLOG) < 0) {
        perror("listen");
        if (close(listen_socket) < 0) {
            perror("close");
        }
        return 1;
    }

    conn_t clients[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++) {
        conn_init(&clients[i]);
    }

    printf("TCP server started at port %d. Waiting for clients...\n",
           server_port);
    fflush(stdout);

    while (1) {
        fd_set read_fds;
        fd_set write_fds;
        FD_ZERO(&read_fds);
        FD_ZERO(&write_fds);

        FD_SET(listen_socket, &read_fds);
        int max_fd = listen_socket;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int client_fd = clients[i].socket_fd;
            if (client_fd < 0) {
                continue;
            }
            if (!clients[i].closing) {
                FD_SET(client_fd, &read_fds);
            }
            if (clients[i].out_len > clients[i].out_sent) {
                FD_SET(client_fd, &write_fds);
            }
            if (client_fd > max_fd) {
                max_fd = client_fd;
            }
        }

        int ready_count = select(max_fd + 1, &read_fds, &write_fds,
                                 NULL, NULL);
        if (ready_count < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            break;
        }

        if (FD_ISSET(listen_socket, &read_fds)) {
            accept_new_clients(listen_socket, clients);
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].socket_fd < 0) {
                continue;
            }
            int client_fd = clients[i].socket_fd;
            if (FD_ISSET(client_fd, &read_fds)) {
                handle_client_read(&clients[i]);
            }
            if (clients[i].socket_fd >= 0 &&
                FD_ISSET(client_fd, &write_fds)) {
                handle_client_write(&clients[i]);
            }
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        conn_close(&clients[i]);
    }
    if (close(listen_socket) < 0) {
        perror("close");
    }
    return 0;
}
