#include <signal.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include "protocol.h"

#define MAX_CLIENTS         (FD_SETSIZE - 4)
#define LISTEN_BACKLOG      256
#define DEFAULT_IDLE_SEC    180
#define MIN_IDLE_SEC        1
#define MAX_IDLE_SEC        3600
#define OUTBUF_SIZE         2048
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
    char out_buf[OUTBUF_SIZE];
    size_t out_len;
    size_t out_sent;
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

static int is_alphanumeric_buf(const char *buffer, size_t length) {
    if (length == 0) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        if (!isalnum((unsigned char)buffer[i])) {
            return 0;
        }
    }
    return 1;
}

static void sanitize_filename(const char *raw_name, char *safe_name,
                              size_t max_len) {
    const char *base_name = extract_basename(raw_name);
    size_t write_idx = 0;

    for (size_t i = 0; base_name[i] != '\0' && write_idx + 1 < max_len; i++) {
        unsigned char ch_val = (unsigned char)base_name[i];
        int is_safe = isalnum(ch_val) || ch_val == '.' ||
                      ch_val == '_' || ch_val == '-';
        if (is_safe) {
            safe_name[write_idx] = (char)ch_val;
        } else {
            safe_name[write_idx] = '_';
        }
        write_idx++;
    }
    safe_name[write_idx] = '\0';
    if (safe_name[0] == '\0' || strcmp(safe_name, ".") == 0 ||
        strcmp(safe_name, "..") == 0) {
        snprintf(safe_name, max_len, "%s", "file.bin");
    }
}

static void close_client(Client *client) {
    if (client->fd < 0) {
        return;
    }
    printf("[%s:%d] Client disconnected.\n", client->ip, client->port);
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
    memset(client, 0, sizeof(*client));
    client->fd = -1;
}

/* out_buf tinh 2 KB du chua batch <= 1 KB + phan hoi cuoi nen khong can realloc */
static void queue_line(Client *client, const char *line) {
    size_t line_len = strlen(line);
    if (client->out_len + line_len + 1 > sizeof(client->out_buf)) {
        return;
    }
    memcpy(client->out_buf + client->out_len, line, line_len);
    client->out_buf[client->out_len + line_len] = '\n';
    client->out_len += line_len + 1;
}

/* Xep thong bao loi vao out_buf va chi dong ket noi sau khi gui het */
static void queue_error_and_close(Client *client, const char *error_msg) {
    queue_line(client, error_msg);
    client->closing = 1;
}

static int process_header_state(Client *client, size_t *offset) {
    size_t avail = client->in_len - *offset;
    size_t scan_len = MAX_HEADER_LEN;
    if (avail < MAX_HEADER_LEN) {
        scan_len = avail;
    }

    char *newline_ptr = memchr(client->in_buf + *offset, '\n', scan_len);
    if (newline_ptr == NULL) {
        if (avail >= MAX_HEADER_LEN) {
            queue_error_and_close(client, "Error: Header too long");
        }
        return 0;
    }

    char *header_line = client->in_buf + *offset;
    *offset += (size_t)(newline_ptr - header_line) + 1;
    *newline_ptr = '\0';
    trim_crlf(header_line);
    if (header_line[0] == '\0') {
        return 1;
    }

    if (strncmp(header_line, "STR ", CMD_STR_LEN) == 0) {
        long str_len = 0;
        if (!parse_long_range(header_line + CMD_STR_LEN,
                              0, MAX_STR_LEN, &str_len)) {
            queue_error_and_close(client, "Error: Invalid header");
            return 0;
        }
        /* STR 0 van sang STATE_STR_BODY de bao loi nhung giu ket noi */
        client->body_need = (size_t)str_len;
        client->state = STATE_STR_BODY;
        return 1;
    }

    if (strncmp(header_line, "FILE ", CMD_FILE_LEN) == 0) {
        char *size_str = header_line + CMD_FILE_LEN;
        char *space_ptr = strchr(size_str, ' ');
        if (space_ptr == NULL || space_ptr == size_str) {
            queue_error_and_close(client, "Error: Invalid header");
            return 0;
        }
        *space_ptr = '\0';
        const char *raw_name = space_ptr + 1;
        if (raw_name[0] == '\0') {
            queue_error_and_close(client, "Error: Invalid header");
            return 0;
        }
        long file_size = 0;
        if (!parse_long_range(size_str, 0, MAX_FILE_SIZE - 1, &file_size)) {
            queue_error_and_close(client, "Error: Invalid header");
            return 0;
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
            return 0;
        }
        client->body_need = (size_t)file_size;
        client->body_got = 0;
        client->state = STATE_FILE_BODY;
        return 1;
    }

    queue_error_and_close(client, "Error: Invalid command");
    return 0;
}

static int process_str_body_state(Client *client, size_t *offset) {
    size_t avail = client->in_len - *offset;
    if (avail < client->body_need) {
        return 0;
    }

    if (is_alphanumeric_buf(client->in_buf + *offset, client->body_need)) {
        char str_buf[MAX_STR_LEN + 1];
        char md5_hex[MD5_HEX_LEN];
        char letters[MD5_HEX_LEN];
        char digits[MD5_HEX_LEN];
        memcpy(str_buf, client->in_buf + *offset, client->body_need);
        str_buf[client->body_need] = '\0';
        md5_hash_string(str_buf, md5_hex);
        split_letters_and_digits(md5_hex, letters, digits);
        queue_line(client, letters);
        queue_line(client, digits);
    } else {
        queue_line(client, ERR_NON_ALPHANUMERIC);
    }
    *offset += client->body_need;
    client->state = STATE_HEADER;
    return 1;
}

static int process_file_body_state(Client *client, size_t *offset) {
    size_t avail = client->in_len - *offset;
    if (client->body_got < client->body_need) {
        if (avail == 0) {
            return 0;
        }
        size_t remaining = client->body_need - client->body_got;
        size_t write_len = remaining;
        if (avail < remaining) {
            write_len = avail;
        }
        size_t written = fwrite(client->in_buf + *offset, 1, write_len,
                                client->file_ptr);
        if (written != write_len) {
            perror("fwrite");
            queue_error_and_close(client, "Error: File write failed");
            return 0;
        }
        client->body_got += write_len;
        *offset += write_len;
    }

    if (client->body_got < client->body_need) {
        return 1;
    }

    fclose(client->file_ptr);
    client->file_ptr = NULL;
    char md5_hex[MD5_HEX_LEN];
    if (!md5_hash_file(client->file_path, md5_hex)) {
        queue_error_and_close(client, "Error: MD5 failed");
        return 0;
    }
    queue_line(client, md5_hex);
    client->state = STATE_HEADER;
    return 1;
}

/* Dung xu ly khi out_buf >= 1 KB de khong bi 1 client cham/khong doc chiem CPU */
static void feed_client(Client *client) {
    size_t offset = 0;

    while (client->fd >= 0 && !client->closing &&
           client->out_len - client->out_sent < OUTBUF_BATCH_LIMIT) {
        int keep_going = 0;
        if (client->state == STATE_HEADER) {
            keep_going = process_header_state(client, &offset);
        } else if (client->state == STATE_STR_BODY) {
            keep_going = process_str_body_state(client, &offset);
        } else if (client->state == STATE_FILE_BODY) {
            keep_going = process_file_body_state(client, &offset);
        }
        if (!keep_going) {
            break;
        }
    }

    if (offset > 0) {
        client->in_len -= offset;
        if (client->in_len > 0) {
            memmove(client->in_buf, client->in_buf + offset, client->in_len);
        }
    }
    /* Con du lieu cho gui thi tam tat doc (backpressure nhu nonblocking_server) */
    if (client->out_len > client->out_sent) {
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
    if (listen_fd >= FD_SETSIZE) {
        fprintf(stderr, "Error: listen socket exceeds FD_SETSIZE\n");
        close(listen_fd);
        return -1;
    }

    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(listen_fd);
        return -1;
    }
    if (set_nonblocking(listen_fd) < 0) {
        perror("ioctl FIONBIO");
        close(listen_fd);
        return -1;
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    serv_addr.sin_port = htons((uint16_t)port);

    if (bind(listen_fd, (struct sockaddr *)&serv_addr,
             sizeof(serv_addr)) < 0) {
        perror("bind");
        close(listen_fd);
        return -1;
    }
    if (listen(listen_fd, LISTEN_BACKLOG) < 0) {
        perror("listen");
        close(listen_fd);
        return -1;
    }
    return listen_fd;
}

/* Drain accept() toi EWOULDBLOCK de nhan het ket noi cho trong 1 luot select() */
static void accept_clients(int listen_fd) {
    while (1) {
        struct sockaddr_in cli_addr;
        memset(&cli_addr, 0, sizeof(cli_addr));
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
        if (slot_idx < 0 || conn_fd >= FD_SETSIZE) {
            close(conn_fd);
            continue;
        }
        if (set_nonblocking(conn_fd) < 0) {
            perror("ioctl FIONBIO");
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
    }
}

/* Drain recv() truc tiep vao in_buf toi EWOULDBLOCK trong 1 luot select() */
static void handle_read(Client *client) {
    while (1) {
        if (client->in_cap - client->in_len < CHUNK_SIZE) {
            size_t new_cap = CHUNK_SIZE;
            if (client->in_cap > 0) {
                new_cap = client->in_cap * 2;
            }
            while (new_cap - client->in_len < CHUNK_SIZE) {
                new_cap *= 2;
            }
            char *grown = realloc(client->in_buf, new_cap);
            if (grown == NULL) {
                close_client(client);
                return;
            }
            client->in_buf = grown;
            client->in_cap = new_cap;
        }
        ssize_t bytes_received = recv(client->fd,
                                      client->in_buf + client->in_len,
                                      CHUNK_SIZE, 0);
        if (bytes_received > 0) {
            client->in_len += (size_t)bytes_received;
            continue;
        }
        if (bytes_received < 0 && errno == EINTR) {
            continue;
        }
        if (bytes_received < 0 && is_would_block()) {
            break;
        }
        close_client(client);
        return;
    }

    if (client->in_len > 0) {
        feed_client(client);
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
    if (client->out_len == 0 && !client->closing) {
        FD_SET(client->fd, &all_rset);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s PortNumber [IdleSec]\n", argv[0]);
        return EXIT_FAILURE;
    }

    long port = 0;
    if (!parse_long_range(argv[1], MIN_PORT, MAX_PORT, &port)) {
        fprintf(stderr, "Usage: %s PortNumber [IdleSec]\n", argv[0]);
        return EXIT_FAILURE;
    }

    long idle_sec = DEFAULT_IDLE_SEC;
    if (argc == 3) {
        if (!parse_long_range(argv[2], MIN_IDLE_SEC, MAX_IDLE_SEC, &idle_sec)) {
            fprintf(stderr, "Usage: %s PortNumber [IdleSec]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    /* Bo qua SIGPIPE de server khong chet khi client dong dot ngot */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return EXIT_FAILURE;
    }
    if (mkdir(RECEIVED_DIR, PERM_DIR) < 0) {
        if (errno != EEXIST) {
            perror("mkdir");
            return EXIT_FAILURE;
        }
    }

    int listen_fd = create_listen_socket((int)port);
    if (listen_fd < 0) {
        return EXIT_FAILURE;
    }

    setvbuf(stdout, NULL, _IOLBF, 0);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
    }
    FD_ZERO(&all_rset);
    FD_ZERO(&all_wset);
    FD_SET(listen_fd, &all_rset);
    max_fd = listen_fd;
    max_idx = -1;

    printf("Server listening on port %ld (idle timeout %lds)...\n",
           port, idle_sec);

    int exit_code = EXIT_SUCCESS;
    while (1) {
        fd_set rset = all_rset;
        fd_set wset = all_wset;
        /* Dat lai timeval moi vong vi select() tren Linux sua doi struct nay */
        struct timeval timeout_val;
        memset(&timeout_val, 0, sizeof(timeout_val));
        timeout_val.tv_sec = idle_sec;
        timeout_val.tv_usec = 0;

        int nready = select(max_fd + 1, &rset, &wset, NULL, &timeout_val);
        if (nready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            exit_code = EXIT_FAILURE;
            break;
        }
        if (nready == 0) {
            break;
        }

        if (FD_ISSET(listen_fd, &rset)) {
            accept_clients(listen_fd);
            nready--;
            if (nready <= 0) {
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
                nready--;
                if (nready <= 0) {
                    break;
                }
            } else if (FD_ISSET(client_fd, &wset)) {
                try_send(&clients[i]);
                nready--;
                if (nready <= 0) {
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
    if (exit_code == EXIT_SUCCESS) {
        printf("Server idle timeout.\n");
    }
    return exit_code;
}
