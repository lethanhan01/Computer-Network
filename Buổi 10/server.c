#include <fcntl.h>
#include <signal.h>
#include <poll.h>
#include "protocol.h"

#define MAX_CLIENTS         1024
#define LISTEN_BACKLOG      256
#define INBUF_INIT_CAP      8192
#define OUTBUF_INIT_CAP     1024
#define OUTBUF_HIGH_WATER   (64 * 1024)
#define MAX_REQ_PER_TICK    1
#define MAX_HEADER_LEN      4096
#define MAX_STR_LEN         (MAX_STR_CMD_BUF - 64)
#define FILE_PATH_MAX       512
#define PERM_DIR            0755
#define CMD_STR_LEN         4
#define CMD_FILE_LEN        5

typedef enum {
    STATE_HEADER = 0,
    STATE_STR_BODY,
    STATE_FILE_BODY
} conn_state_t;

typedef struct {
    int socket_fd;
    char client_ip[INET_ADDRSTRLEN];
    int client_port;
    conn_state_t state;
    char *in_buf;
    size_t in_len;
    size_t in_cap;
    size_t body_need;
    size_t body_got;
    FILE *file_ptr;
    char file_path[FILE_PATH_MAX];
    char file_name[SAFE_FILENAME_MAX];
    char *out_buf;
    size_t out_len;
    size_t out_sent;
    size_t out_cap;
    int closing;
    int more_work;
} conn_t;

/* Backpressure: tam dung doc/xu ly khi phan hoi ton dong >= 64 KB */
static int client_out_full(const conn_t *conn) {
    return (conn->out_len - conn->out_sent) >= OUTBUF_HIGH_WATER;
}

static void close_checked(int socket_fd) {
    if (close(socket_fd) < 0) {
        perror("close");
    }
}

/* Non-blocking giup poll() khong bi chan boi mot client cham */
static int set_nonblocking(int socket_fd) {
    int flags = fcntl(socket_fd, F_GETFL, 0);
    return (flags < 0) ? -1 : fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK);
}

static void conn_close(conn_t *conn) {
    if (conn->socket_fd < 0) {
        return;
    }
    printf("[%s:%d] Client disconnected.\n",
           conn->client_ip, conn->client_port);
    fflush(stdout);
    close_checked(conn->socket_fd);
    /* Xoa file do dang neu client ngat ket noi giua chung */
    if (conn->file_ptr != NULL) {
        fclose(conn->file_ptr);
        remove(conn->file_path);
    }
    free(conn->in_buf);
    free(conn->out_buf);
    memset(conn, 0, sizeof(*conn));
    conn->socket_fd = -1;
}

static int ensure_buf_cap(char **buf_ptr, size_t *cap_ptr,
                          size_t init_cap, size_t needed_cap) {
    if (needed_cap <= *cap_ptr) {
        return 0;
    }
    size_t new_cap = (*cap_ptr > 0) ? *cap_ptr : init_cap;
    while (new_cap < needed_cap) {
        new_cap *= 2;
    }
    char *grown_buf = realloc(*buf_ptr, new_cap);
    if (grown_buf == NULL) {
        return -1;
    }
    *buf_ptr = grown_buf;
    *cap_ptr = new_cap;
    return 0;
}

/* Chan tran 1 MB de tranh tran RAM khi client khong doc phan hoi */
static int queue_line(conn_t *conn, const char *line) {
    size_t line_len = strlen(line);
    if (conn->out_len + line_len + 1 > 1024 * 1024) {
        return -1;
    }
    if (ensure_buf_cap(&conn->out_buf, &conn->out_cap, OUTBUF_INIT_CAP,
                       conn->out_len + line_len + 1) < 0) {
        return -1;
    }
    memcpy(conn->out_buf + conn->out_len, line, line_len);
    conn->out_buf[conn->out_len + line_len] = '\n';
    conn->out_len += line_len + 1;
    return 0;
}

/* Xep thong bao loi vao out_buf va cho xa het truoc khi dong ket noi */
static void queue_error_and_close(conn_t *conn, const char *error_msg) {
    if (queue_line(conn, error_msg) < 0) {
        conn_close(conn);
        return;
    }
    conn->closing = 1;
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

static void finalize_file_request(conn_t *conn) {
    if (conn->file_ptr != NULL) {
        fclose(conn->file_ptr);
        conn->file_ptr = NULL;
    }

    char md5_hex[MD5_HEX_LEN];
    if (!md5_hash_file(conn->file_path, md5_hex)) {
        queue_error_and_close(conn, "Error: Cannot calculate MD5 on server");
        return;
    }

    printf("[%s:%d] Received file: \"%s\"\n"
           "    Saved at     : %s\n"
           "    File size    : %zu bytes\n",
           conn->client_ip, conn->client_port,
           conn->file_name, conn->file_path, conn->body_need);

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
            fclose(read_ptr);
        }
    }

    printf("    MD5          : %s\n", md5_hex);
    fflush(stdout);
    if (queue_line(conn, md5_hex) < 0) {
        conn_close(conn);
        return;
    }
    conn->state = STATE_HEADER;
}

/* Gioi han MAX_REQ_PER_TICK moi luot poll() de tranh 1 client lam doi client khac */
static void feed_client(conn_t *conn) {
    size_t offset = 0;
    int req_done = 0;
    conn->more_work = 0;

    while (conn->socket_fd >= 0 && !conn->closing) {
        if (req_done >= MAX_REQ_PER_TICK || client_out_full(conn)) {
            /* Chi bat more_work khi con byte ton; thieu byte thi giu 0 de poll() ngu */
            conn->more_work = (offset < conn->in_len);
            break;
        }
        size_t avail = conn->in_len - offset;

        if (conn->state == STATE_HEADER) {
            char *newline_ptr = memchr(conn->in_buf + offset, '\n', avail);
            if (newline_ptr == NULL) {
                if (avail >= MAX_HEADER_LEN) {
                    queue_error_and_close(conn, "Error: Header too long");
                }
                break;
            }
            size_t line_len = (size_t)(newline_ptr - (conn->in_buf + offset));
            if (line_len >= MAX_HEADER_LEN) {
                queue_error_and_close(conn, "Error: Header too long");
                break;
            }

            char header_line[MAX_HEADER_LEN];
            memcpy(header_line, conn->in_buf + offset, line_len);
            header_line[line_len] = '\0';
            trim_crlf(header_line);
            offset += line_len + 1;

            if (header_line[0] == '\0') {
                continue;
            }
            if (strncmp(header_line, "STR ", CMD_STR_LEN) == 0) {
                long str_len = 0;
                if (!parse_non_negative_long(header_line + CMD_STR_LEN,
                                             &str_len)) {
                    queue_error_and_close(conn, "Error: Invalid header");
                    break;
                }
                /* STR 0: xau rong khong hop le -> bao loi nhung van giu ket noi */
                if (str_len == 0) {
                    if (queue_line(conn, ERR_NON_ALPHANUMERIC) < 0) {
                        conn_close(conn);
                        break;
                    }
                    req_done++;
                    continue;
                }
                if (str_len > MAX_STR_LEN) {
                    queue_error_and_close(conn, "Error: String too long");
                    break;
                }
                conn->body_need = (size_t)str_len;
                conn->state = STATE_STR_BODY;
            } else if (strncmp(header_line, "FILE ", CMD_FILE_LEN) == 0) {
                char *size_str = header_line + CMD_FILE_LEN;
                char *space_ptr = strchr(size_str, ' ');
                if (space_ptr == NULL || space_ptr == size_str) {
                    queue_error_and_close(conn, "Error: Invalid header");
                    break;
                }
                *space_ptr = '\0';
                const char *raw_name = space_ptr + 1;
                long file_size = 0;
                if (!parse_non_negative_long(size_str, &file_size) ||
                    raw_name[0] == '\0') {
                    queue_error_and_close(conn, "Error: Invalid header");
                    break;
                }
                if (file_size >= MAX_FILE_SIZE) {
                    queue_error_and_close(conn,
                                          "Error: File size must be < 10MB.");
                    break;
                }
                sanitize_filename(raw_name, conn->file_name,
                                  sizeof(conn->file_name));
                snprintf(conn->file_path, sizeof(conn->file_path),
                         "%s/%s_%d_%s", RECEIVED_DIR, conn->client_ip,
                         conn->client_port, conn->file_name);
                conn->file_ptr = fopen(conn->file_path, "wb");
                if (conn->file_ptr == NULL) {
                    perror("fopen");
                    queue_error_and_close(conn, "Error: Cannot create file");
                    break;
                }
                conn->body_need = (size_t)file_size;
                conn->body_got = 0;
                if (conn->body_need == 0) {
                    finalize_file_request(conn);
                    req_done++;
                } else {
                    conn->state = STATE_FILE_BODY;
                }
            } else {
                queue_error_and_close(conn, "Error: Invalid command");
                break;
            }
        } else if (conn->state == STATE_STR_BODY) {
            if (avail < conn->body_need) {
                break;
            }
            char str_buf[MAX_STR_LEN + 1];
            memcpy(str_buf, conn->in_buf + offset, conn->body_need);
            str_buf[conn->body_need] = '\0';

            if (is_alphanumeric_buf(conn->in_buf + offset, conn->body_need)) {
                char md5_hex[MD5_HEX_LEN];
                char letters[MD5_HEX_LEN];
                char digits[MD5_HEX_LEN];
                md5_hash_string(str_buf, md5_hex);
                split_letters_and_digits(md5_hex, letters, digits);
                printf("[%s:%d] Received string: \"%s\"\n"
                       "    MD5          : %s\n"
                       "    Letters      : %s\n"
                       "    Digits       : %s\n",
                       conn->client_ip, conn->client_port,
                       str_buf, md5_hex, letters, digits);
                fflush(stdout);
                if (queue_line(conn, letters) < 0 ||
                    queue_line(conn, digits) < 0) {
                    conn_close(conn);
                    break;
                }
            } else {
                printf("[%s:%d] Received string: \"%s\"\n"
                       "    -> %s. Error message sent.\n",
                       conn->client_ip, conn->client_port,
                       str_buf, ERR_NON_ALPHANUMERIC);
                fflush(stdout);
                if (queue_line(conn, ERR_NON_ALPHANUMERIC) < 0) {
                    conn_close(conn);
                    break;
                }
            }
            offset += conn->body_need;
            conn->state = STATE_HEADER;
            req_done++;
        } else if (conn->state == STATE_FILE_BODY) {
            if (avail == 0) {
                break;
            }
            size_t remaining = conn->body_need - conn->body_got;
            size_t write_len = (avail < remaining) ? avail : remaining;
            if (fwrite(conn->in_buf + offset, 1, write_len,
                       conn->file_ptr) != write_len) {
                perror("fwrite");
                queue_error_and_close(conn, "Error: File write failed");
                break;
            }
            conn->body_got += write_len;
            offset += write_len;
            if (conn->body_got == conn->body_need) {
                finalize_file_request(conn);
                req_done++;
            }
        }
    }

    if (conn->socket_fd >= 0 && offset > 0) {
        if (offset >= conn->in_len) {
            conn->in_len = 0;
        } else {
            memmove(conn->in_buf, conn->in_buf + offset,
                    conn->in_len - offset);
            conn->in_len -= offset;
        }
    }
}

/* Drain accept() den EAGAIN de khong sot ket noi trong 1 vong poll() */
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
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                perror("accept");
            }
            break;
        }

        int slot_idx = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].socket_fd < 0) {
                slot_idx = i;
                break;
            }
        }
        if (slot_idx < 0 || set_nonblocking(client_socket) < 0) {
            close_checked(client_socket);
            continue;
        }

        memset(&clients[slot_idx], 0, sizeof(conn_t));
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
        if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
            conn_close(conn);
        }
        return;
    }
    if (ensure_buf_cap(&conn->in_buf, &conn->in_cap, INBUF_INIT_CAP,
                       conn->in_len + (size_t)bytes_received) < 0) {
        conn_close(conn);
        return;
    }
    memcpy(conn->in_buf + conn->in_len, recv_buffer, (size_t)bytes_received);
    conn->in_len += (size_t)bytes_received;
    feed_client(conn);
}

/* Xa dan out_buf (partial write) va chi dong khi gui het phan hoi cuoi */
static void handle_client_write(conn_t *conn) {
    if (conn->out_sent < conn->out_len) {
        ssize_t bytes_sent = send(conn->socket_fd,
                                  conn->out_buf + conn->out_sent,
                                  conn->out_len - conn->out_sent,
                                  MSG_NOSIGNAL);
        if (bytes_sent < 0) {
            if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                conn_close(conn);
            }
            return;
        }
        conn->out_sent += (size_t)bytes_sent;
    }
    if (conn->out_sent >= conn->out_len) {
        conn->out_len = 0;
        conn->out_sent = 0;
        if (conn->closing) {
            conn_close(conn);
        }
    }
}

static int create_listen_socket(int server_port) {
    int listen_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_socket < 0) {
        perror("socket");
        return -1;
    }

    int reuse_opt = 1;
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(server_port);

    if (setsockopt(listen_socket, SOL_SOCKET, SO_REUSEADDR,
                   &reuse_opt, sizeof(reuse_opt)) < 0 ||
        set_nonblocking(listen_socket) < 0 ||
        bind(listen_socket, (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0 ||
        listen(listen_socket, LISTEN_BACKLOG) < 0) {
        perror("listen socket setup");
        close_checked(listen_socket);
        return -1;
    }
    return listen_socket;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s PortNumber\nExample: %s 5500\n",
                argv[0], argv[0]);
        return 1;
    }

    int server_port = 0;
    if (!parse_and_validate_port(argv[1], &server_port)) {
        fprintf(stderr,
                "Error: Invalid port number '%s' (must be 1 - 65535)\n"
                "Usage: %s PortNumber\n", argv[1], argv[0]);
        return 1;
    }

    /* Bo qua SIGPIPE de server khong bi tat khi client dong dot ngot */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }
    if (mkdir(RECEIVED_DIR, PERM_DIR) < 0 && errno != EEXIST) {
        perror("mkdir");
        return 1;
    }

    int listen_socket = create_listen_socket(server_port);
    if (listen_socket < 0) {
        return 1;
    }

    conn_t clients[MAX_CLIENTS];
    memset(clients, 0, sizeof(clients));
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].socket_fd = -1;
    }

    printf("TCP server started at port %d. Waiting for clients...\n",
           server_port);
    fflush(stdout);

    struct pollfd fds[MAX_CLIENTS + 1];
    int slot_map[MAX_CLIENTS + 1];

    while (1) {
        nfds_t nfds = 0;
        int any_more_work = 0;
        fds[nfds].fd = listen_socket;
        fds[nfds].events = POLLIN;
        fds[nfds].revents = 0;
        slot_map[nfds] = -1;
        nfds++;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int client_fd = clients[i].socket_fd;
            if (client_fd < 0) {
                continue;
            }
            int out_full = client_out_full(&clients[i]);
            short events = 0;
            /* Tat POLLIN khi closing, con more_work hoac out_buf day (backpressure) */
            if (!clients[i].closing && !clients[i].more_work && !out_full) {
                events |= POLLIN;
            }
            if (clients[i].out_len > clients[i].out_sent) {
                events |= POLLOUT;
            }
            if (!clients[i].closing && clients[i].more_work && !out_full) {
                any_more_work = 1;
            }
            fds[nfds].fd = client_fd;
            fds[nfds].events = events;
            fds[nfds].revents = 0;
            slot_map[nfds] = i;
            nfds++;
        }

        /* timeout=0 chi khi con more_work de phuc vu xen ke; nguoc lai ngu (-1) */
        int ready_count = poll(fds, nfds, any_more_work ? 0 : -1);
        if (ready_count < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }

        if (fds[0].revents & POLLIN) {
            accept_new_clients(listen_socket, clients);
        }
        for (nfds_t k = 1; k < nfds; k++) {
            int idx = slot_map[k];
            if (clients[idx].socket_fd < 0) {
                continue;
            }
            if (fds[k].revents & (POLLERR | POLLNVAL)) {
                conn_close(&clients[idx]);
                continue;
            }
            /* Doc POLLIN truoc POLLHUP de vet not du lieu con lai truoc khi dong */
            if (fds[k].revents & POLLIN) {
                handle_client_read(&clients[idx]);
            }
            if (clients[idx].socket_fd >= 0 &&
                (fds[k].revents & POLLHUP)) {
                conn_close(&clients[idx]);
                continue;
            }
            if (clients[idx].socket_fd >= 0 &&
                !(fds[k].revents & POLLIN) &&
                !clients[idx].closing && clients[idx].more_work &&
                !client_out_full(&clients[idx])) {
                feed_client(&clients[idx]);
            }
            if (clients[idx].socket_fd >= 0 &&
                (fds[k].revents & POLLOUT)) {
                handle_client_write(&clients[idx]);
            }
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        conn_close(&clients[i]);
    }
    close_checked(listen_socket);
    return 0;
}
