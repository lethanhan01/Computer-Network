#include <signal.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include "protocol.h"

#define MAX_CLIENTS         (FD_SETSIZE - 4)
#define LISTEN_BACKLOG      256
#define DEFAULT_IDLE_SEC    180
#define MIN_IDLE_SEC        1
#define MAX_IDLE_SEC        3600
#define INBUF_INIT_CAP      8192
#define OUTBUF_INIT_CAP     1024
#define OUTBUF_BATCH_LIMIT  1024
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
    int fd;
    char ip[INET_ADDRSTRLEN];
    int port;
    conn_state_t state;
    char *in_buf;
    size_t in_len;
    size_t in_cap;
    size_t body_need;
    size_t body_got;
    FILE *file_ptr;
    char file_path[FILE_PATH_MAX];
    char *out_buf;
    size_t out_len;
    size_t out_sent;
    size_t out_cap;
    int closing;
} Client;

static Client clients[MAX_CLIENTS];
static fd_set all_rset;
static fd_set all_wset;
static int max_fd;
static int max_idx;

/* Dat non-blocking bang ioctl(FIONBIO) theo so do HW11 */
static int set_nonblocking(int socket_fd) {
    int nonblock_on = 1;
    return ioctl(socket_fd, FIONBIO, &nonblock_on);
}

static int is_would_block(void) {
    return errno == EAGAIN || errno == EWOULDBLOCK;
}

static void close_client(Client *client) {
    if (client->fd < 0) {
        return;
    }
    printf("[%s:%d] Client disconnected.\n", client->ip, client->port);
    fflush(stdout);
    /* Go fd khoi ca 2 tap select() truoc khi close() de tranh EBADF */
    FD_CLR(client->fd, &all_rset);
    FD_CLR(client->fd, &all_wset);
    if (close(client->fd) < 0) {
        perror("close");
    }
    /* Xoa file do dang neu client ngat ket noi giua chung */
    if (client->file_ptr != NULL) {
        fclose(client->file_ptr);
        remove(client->file_path);
    }
    free(client->in_buf);
    free(client->out_buf);
    memset(client, 0, sizeof(*client));
    client->fd = -1;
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

static int queue_line(Client *client, const char *line) {
    size_t line_len = strlen(line);
    if (ensure_buf_cap(&client->out_buf, &client->out_cap, OUTBUF_INIT_CAP,
                       client->out_len + line_len + 1) < 0) {
        return -1;
    }
    memcpy(client->out_buf + client->out_len, line, line_len);
    client->out_buf[client->out_len + line_len] = '\n';
    client->out_len += line_len + 1;
    return 0;
}

/* Xep thong bao loi vao out_buf va chi dong ket noi sau khi gui het */
static void queue_error_and_close(Client *client, const char *error_msg) {
    if (queue_line(client, error_msg) < 0) {
        close_client(client);
        return;
    }
    client->closing = 1;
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

static void finalize_file(Client *client) {
    if (client->file_ptr != NULL) {
        fclose(client->file_ptr);
        client->file_ptr = NULL;
    }
    char md5_hex[MD5_HEX_LEN];
    if (!md5_hash_file(client->file_path, md5_hex)) {
        queue_error_and_close(client, "Error: Cannot calculate MD5 on server");
        return;
    }
    if (queue_line(client, md5_hex) < 0) {
        close_client(client);
        return;
    }
    client->state = STATE_HEADER;
}

/* Dung xu ly khi out_buf >= 1 KB de khong bi 1 client cham/khong doc chiem CPU */
static void feed_client(Client *client) {
    size_t offset = 0;

    while (client->fd >= 0 && !client->closing &&
           client->out_len - client->out_sent < OUTBUF_BATCH_LIMIT) {
        size_t avail = client->in_len - offset;

        if (client->state == STATE_HEADER) {
            char *newline_ptr = memchr(client->in_buf + offset, '\n', avail);
            if (newline_ptr == NULL) {
                if (avail >= MAX_HEADER_LEN) {
                    queue_error_and_close(client, "Error: Header too long");
                }
                break;
            }
            size_t line_len = (size_t)(newline_ptr - (client->in_buf + offset));
            if (line_len >= MAX_HEADER_LEN) {
                queue_error_and_close(client, "Error: Header too long");
                break;
            }

            char header_line[MAX_HEADER_LEN];
            memcpy(header_line, client->in_buf + offset, line_len);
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
                    queue_error_and_close(client, "Error: Invalid header");
                    break;
                }
                /* STR 0: xau rong khong hop le -> bao loi nhung van giu ket noi */
                if (str_len == 0) {
                    if (queue_line(client, ERR_NON_ALPHANUMERIC) < 0) {
                        close_client(client);
                        break;
                    }
                    continue;
                }
                if (str_len > MAX_STR_LEN) {
                    queue_error_and_close(client, "Error: String too long");
                    break;
                }
                client->body_need = (size_t)str_len;
                client->state = STATE_STR_BODY;
            } else if (strncmp(header_line, "FILE ", CMD_FILE_LEN) == 0) {
                char *size_str = header_line + CMD_FILE_LEN;
                char *space_ptr = strchr(size_str, ' ');
                if (space_ptr == NULL || space_ptr == size_str) {
                    queue_error_and_close(client, "Error: Invalid header");
                    break;
                }
                *space_ptr = '\0';
                const char *raw_name = space_ptr + 1;
                long file_size = 0;
                if (!parse_non_negative_long(size_str, &file_size) ||
                    raw_name[0] == '\0') {
                    queue_error_and_close(client, "Error: Invalid header");
                    break;
                }
                if (file_size >= MAX_FILE_SIZE) {
                    queue_error_and_close(client,
                                          "Error: File size must be < 10MB.");
                    break;
                }
                char safe_name[SAFE_FILENAME_MAX];
                sanitize_filename(raw_name, safe_name, sizeof(safe_name));
                snprintf(client->file_path, sizeof(client->file_path),
                         "%s/%s_%d_%s", RECEIVED_DIR, client->ip,
                         client->port, safe_name);
                client->file_ptr = fopen(client->file_path, "wb");
                if (client->file_ptr == NULL) {
                    perror("fopen");
                    queue_error_and_close(client, "Error: Cannot create file");
                    break;
                }
                client->body_need = (size_t)file_size;
                client->body_got = 0;
                if (client->body_need == 0) {
                    finalize_file(client);
                } else {
                    client->state = STATE_FILE_BODY;
                }
            } else {
                queue_error_and_close(client, "Error: Invalid command");
                break;
            }
        } else if (client->state == STATE_STR_BODY) {
            if (avail < client->body_need) {
                break;
            }
            if (is_alphanumeric_buf(client->in_buf + offset,
                                    client->body_need)) {
                char str_buf[MAX_STR_LEN + 1];
                char md5_hex[MD5_HEX_LEN];
                char letters[MD5_HEX_LEN];
                char digits[MD5_HEX_LEN];
                memcpy(str_buf, client->in_buf + offset, client->body_need);
                str_buf[client->body_need] = '\0';
                md5_hash_string(str_buf, md5_hex);
                split_letters_and_digits(md5_hex, letters, digits);
                if (queue_line(client, letters) < 0 ||
                    queue_line(client, digits) < 0) {
                    close_client(client);
                    break;
                }
            } else if (queue_line(client, ERR_NON_ALPHANUMERIC) < 0) {
                close_client(client);
                break;
            }
            offset += client->body_need;
            client->state = STATE_HEADER;
        } else if (client->state == STATE_FILE_BODY) {
            if (avail == 0) {
                break;
            }
            size_t remaining = client->body_need - client->body_got;
            size_t write_len = (avail < remaining) ? avail : remaining;
            if (fwrite(client->in_buf + offset, 1, write_len,
                       client->file_ptr) != write_len) {
                perror("fwrite");
                queue_error_and_close(client, "Error: File write failed");
                break;
            }
            client->body_got += write_len;
            offset += write_len;
            if (client->body_got == client->body_need) {
                finalize_file(client);
            }
        }
    }

    if (client->fd >= 0 && offset > 0) {
        if (offset >= client->in_len) {
            client->in_len = 0;
        } else {
            memmove(client->in_buf, client->in_buf + offset,
                    client->in_len - offset);
            client->in_len -= offset;
        }
    }
    /* Con du lieu cho gui thi tam tat doc (backpressure nhu nonblocking_server) */
    if (client->fd >= 0 && client->out_len > client->out_sent) {
        FD_CLR(client->fd, &all_rset);
        FD_SET(client->fd, &all_wset);
    }
}

static int create_listen_socket(int port) {
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket");
        return -1;
    }

    int opt = 1;
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    serv_addr.sin_port = htons(port);

    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0 ||
        listen_fd >= FD_SETSIZE ||
        set_nonblocking(listen_fd) < 0 ||
        bind(listen_fd, (struct sockaddr *)&serv_addr,
             sizeof(serv_addr)) < 0 ||
        listen(listen_fd, LISTEN_BACKLOG) < 0) {
        perror("listen socket setup");
        close(listen_fd);
        return -1;
    }
    return listen_fd;
}

/* Drain accept() toi EWOULDBLOCK de nhan het ket noi cho trong 1 luot select() */
static void accept_clients(int listen_fd) {
    while (1) {
        struct sockaddr_in cli_addr;
        socklen_t cli_len = sizeof(cli_addr);
        int conn_fd = accept(listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
        if (conn_fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (!is_would_block()) {
                perror("accept");
            }
            break;
        }

        int slot_idx = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd < 0) {
                slot_idx = i;
                break;
            }
        }
        if (slot_idx < 0 || conn_fd >= FD_SETSIZE ||
            set_nonblocking(conn_fd) < 0) {
            close(conn_fd);
            continue;
        }

        memset(&clients[slot_idx], 0, sizeof(Client));
        clients[slot_idx].fd = conn_fd;
        inet_ntop(AF_INET, &cli_addr.sin_addr, clients[slot_idx].ip,
                  sizeof(clients[slot_idx].ip));
        clients[slot_idx].port = ntohs(cli_addr.sin_port);
        FD_SET(conn_fd, &all_rset);
        if (conn_fd > max_fd) {
            max_fd = conn_fd;
        }
        if (slot_idx > max_idx) {
            max_idx = slot_idx;
        }
        printf("[%s:%d] Client connected.\n",
               clients[slot_idx].ip, clients[slot_idx].port);
        fflush(stdout);
    }
}

/* Drain recv() toi EWOULDBLOCK trong 1 luot select() roi xu ly in_buf */
static void handle_read(Client *client) {
    char recv_buf[CHUNK_SIZE];
    int got_eof = 0;

    while (1) {
        ssize_t bytes_received = recv(client->fd, recv_buf,
                                      sizeof(recv_buf), 0);
        if (bytes_received > 0) {
            if (ensure_buf_cap(&client->in_buf, &client->in_cap,
                               INBUF_INIT_CAP,
                               client->in_len + (size_t)bytes_received) < 0) {
                close_client(client);
                return;
            }
            memcpy(client->in_buf + client->in_len, recv_buf,
                   (size_t)bytes_received);
            client->in_len += (size_t)bytes_received;
            continue;
        }
        if (bytes_received == 0) {
            got_eof = 1;
            break;
        }
        if (errno == EINTR) {
            continue;
        }
        if (is_would_block()) {
            break;
        }
        close_client(client);
        return;
    }

    if (client->in_len > 0) {
        feed_client(client);
    }
    if (client->fd >= 0 && got_eof) {
        /* Con phan hoi chua gui thi doi xa not; rong thi dong ngay */
        if (client->out_len > client->out_sent) {
            client->closing = 1;
        } else {
            close_client(client);
        }
    }
}

/* Gui 1 lan khi select() bao ghi duoc; giu phan du neu thieu hoac EWOULDBLOCK */
static void try_send(Client *client) {
    ssize_t bytes_sent = send(client->fd, client->out_buf + client->out_sent,
                              client->out_len - client->out_sent, MSG_NOSIGNAL);
    if (bytes_sent < 0) {
        if (errno != EINTR && !is_would_block()) {
            close_client(client);
        }
        return;
    }
    client->out_sent += (size_t)bytes_sent;
    if (client->out_sent < client->out_len) {
        return;
    }

    client->out_len = 0;
    client->out_sent = 0;
    FD_CLR(client->fd, &all_wset);
    if (client->closing) {
        close_client(client);
        return;
    }
    if (client->in_len > 0) {
        feed_client(client);
    }
    if (client->fd >= 0 && client->out_len == 0 && !client->closing) {
        FD_SET(client->fd, &all_rset);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s PortNumber [IdleSec]\n", argv[0]);
        return EXIT_FAILURE;
    }

    int port = 0;
    if (!parse_and_validate_port(argv[1], &port)) {
        fprintf(stderr, "Error: Invalid port '%s' (1 - 65535)\n", argv[1]);
        return EXIT_FAILURE;
    }

    int idle_sec = DEFAULT_IDLE_SEC;
    if (argc == 3) {
        long parsed_idle = 0;
        if (!parse_non_negative_long(argv[2], &parsed_idle) ||
            parsed_idle < MIN_IDLE_SEC || parsed_idle > MAX_IDLE_SEC) {
            fprintf(stderr, "Error: Invalid IdleSec '%s' (1 - 3600)\n",
                    argv[2]);
            return EXIT_FAILURE;
        }
        idle_sec = (int)parsed_idle;
    }

    /* Bo qua SIGPIPE de server khong chet khi client dong dot ngot */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return EXIT_FAILURE;
    }
    if (mkdir(RECEIVED_DIR, PERM_DIR) < 0 && errno != EEXIST) {
        perror("mkdir");
        return EXIT_FAILURE;
    }

    int listen_fd = create_listen_socket(port);
    if (listen_fd < 0) {
        return EXIT_FAILURE;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
    }
    FD_ZERO(&all_rset);
    FD_ZERO(&all_wset);
    FD_SET(listen_fd, &all_rset);
    max_fd = listen_fd;
    max_idx = -1;

    printf("Server listening on port %d (idle timeout %ds)...\n",
           port, idle_sec);
    fflush(stdout);

    int timed_out = 0;
    for (;;) {
        fd_set rset = all_rset;
        fd_set wset = all_wset;
        /* Dat lai timeval moi vong vi select() tren Linux sua doi struct nay */
        struct timeval timeout_val = { idle_sec, 0 };

        int nready = select(max_fd + 1, &rset, &wset, NULL, &timeout_val);
        if (nready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            break;
        }
        if (nready == 0) {
            timed_out = 1;
            break;
        }

        if (FD_ISSET(listen_fd, &rset)) {
            accept_clients(listen_fd);
            if (--nready <= 0) {
                continue;
            }
        }
        for (int i = 0; i <= max_idx; i++) {
            int client_fd = clients[i].fd;
            if (client_fd < 0) {
                continue;
            }
            if (FD_ISSET(client_fd, &rset)) {
                handle_read(&clients[i]);
                if (--nready <= 0) {
                    break;
                }
            } else if (FD_ISSET(client_fd, &wset)) {
                try_send(&clients[i]);
                if (--nready <= 0) {
                    break;
                }
            }
        }
    }

    for (int i = 0; i <= max_idx; i++) {
        close_client(&clients[i]);
    }
    if (close(listen_fd) < 0) {
        perror("close");
    }
    if (timed_out) {
        printf("Server idle timeout.\n");
        fflush(stdout);
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}
