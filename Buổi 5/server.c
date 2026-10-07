/**
 * @file server.c
 * @brief UDP Server cho Bài tập tuần 5: Đăng nhập, Quản lý tài khoản & Mã hóa SHA-256.
 * Học phần: IT4062 - Lập trình mạng
 * 
 * Mã nguồn kế thừa cấu trúc UDP Server từ Buổi 4 và bổ sung các module nghiệp vụ HW5.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <time.h>

#include "protocol.h"
#include "account.h"

#define MAX_SESSIONS 32

/* Trạng thái phiên làm việc của từng Client */
typedef enum {
    STATE_WAIT_USER = 0,    /* Chờ Client gửi username */
    STATE_WAIT_PASS,        /* Chờ Client gửi password */
    STATE_LOGGED_IN         /* Đã đăng nhập, nhận chuỗi để hash SHA-256 */
} SessionState;

/* Cấu trúc lưu thông tin phiên của một Client */
typedef struct {
    struct sockaddr_in address;     /* Địa chỉ IP và Port của Client */
    int active;                     /* 1 = slot đang được sử dụng, 0 = trống */
    SessionState state;             /* Trạng thái hiện tại của phiên */
    char username[MAX_USER_LEN];    /* Username đang đăng nhập hoặc đã xác thực */
    time_t last_active;             /* Thời điểm hoạt động gần nhất để dọn dẹp LRU */
} ClientSession;

static int g_server_sock = -1;

/**
 * @brief Xử lý tín hiệu SIGINT (Ctrl+C) để đóng socket và thoát an toàn.
 */
static void handle_signal(int sig) {
    (void)sig;
    printf("\n[Server] Shutting down UDP server...\n");
    if (g_server_sock >= 0) {
        close(g_server_sock);
        g_server_sock = -1;
    }
    exit(0);
}

int main(int argc, char *argv[]) {
    /* Kiểm tra tham số dòng lệnh */
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <PortNumber>\n", argv[0]);
        fprintf(stderr, "Example: %s 5500\n", argv[0]);
        return EXIT_FAILURE;
    }

    int port = 0;
    if (!parse_and_validate_port(argv[1], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'. Port must be between %d and %d.\n",
                argv[1], MIN_PORT, MAX_PORT);
        return EXIT_FAILURE;
    }

    /* Tải cơ sở dữ liệu tài khoản từ account.txt */
    Account *account_list = load_accounts(DEFAULT_ACCOUNT_FILE);
    if (!account_list) {
        fprintf(stderr, "[Warning] Could not load '%s' or file is empty.\n", DEFAULT_ACCOUNT_FILE);
    }

    int server_sock;
    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;
    socklen_t sin_size;
    char buff[BUFFER_SIZE];

    /* Khởi tạo socket UDP */
    if ((server_sock = socket(AF_INET, SOCK_DGRAM, 0)) == -1) {
        perror("Error creating UDP socket");
        return EXIT_FAILURE;
    }
    g_server_sock = server_sock;
    signal(SIGINT, handle_signal);

    int reuse_opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &reuse_opt, sizeof(reuse_opt));

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("Error binding socket");
        close(server_sock);
        return EXIT_FAILURE;
    }

    printf("[Server] UDP Authentication & Password Encoder Server is running on port %d...\n", port);
    fflush(stdout);

    /* Khởi tạo danh sách phiên */
    ClientSession sessions[MAX_SESSIONS];
    for (int i = 0; i < MAX_SESSIONS; i++) {
        sessions[i].active = 0;
        sessions[i].state = STATE_WAIT_USER;
        sessions[i].username[0] = '\0';
        memset(&sessions[i].address, 0, sizeof(sessions[i].address));
    }

    while (1) {
        sin_size = sizeof(struct sockaddr_in);
        int bytes_received = recvfrom(server_sock, buff, BUFFER_SIZE - 1, 0,
                                      (struct sockaddr *)&client_addr, &sin_size);
        if (bytes_received < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("Error in recvfrom");
            continue;
        }

        buff[bytes_received] = '\0';
        trim_crlf(buff);

        /* Tìm phiên tương ứng của Client */
        int session_idx = -1;
        for (int i = 0; i < MAX_SESSIONS; i++) {
            if (sessions[i].active && are_sockaddrs_equal(&sessions[i].address, &client_addr)) {
                session_idx = i;
                break;
            }
        }

        /* Nếu chưa có phiên, cấp phát slot mới */
        if (session_idx == -1) {
            for (int i = 0; i < MAX_SESSIONS; i++) {
                if (!sessions[i].active) {
                    session_idx = i;
                    break;
                }
            }

            /* Nếu đầy toàn bộ slot, tái sử dụng phiên có thời gian nhàn rỗi lâu nhất (LRU eviction) */
            if (session_idx == -1) {
                int oldest_idx = 0;
                time_t oldest_time = sessions[0].last_active;
                for (int i = 1; i < MAX_SESSIONS; i++) {
                    if (sessions[i].last_active < oldest_time) {
                        oldest_time = sessions[i].last_active;
                        oldest_idx = i;
                    }
                }
                session_idx = oldest_idx;
            }

            sessions[session_idx].active = 1;
            sessions[session_idx].address = client_addr;
            sessions[session_idx].state = STATE_WAIT_USER;
            sessions[session_idx].username[0] = '\0';
        }

        /* Cập nhật thời điểm hoạt động của phiên */
        sessions[session_idx].last_active = time(NULL);
        ClientSession *session = &sessions[session_idx];

        /* Máy trạng thái xử lý logic phiên */
        if (session->state == STATE_WAIT_USER) {
            size_t copy_len = strlen(buff);
            if (copy_len >= sizeof(session->username)) {
                copy_len = sizeof(session->username) - 1;
            }
            memcpy(session->username, buff, copy_len);
            session->username[copy_len] = '\0';
            session->state = STATE_WAIT_PASS;

            printf("[Server] [%s:%d] Client submitted username: '%s' -> Sending '%s'\n",
                   inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                   session->username, MSG_INSERT_PASSWORD);
            fflush(stdout);

            sendto(server_sock, MSG_INSERT_PASSWORD, strlen(MSG_INSERT_PASSWORD), 0,
                   (struct sockaddr *)&client_addr, sin_size);
        } else if (session->state == STATE_WAIT_PASS) {
            Account *acc = find_account(account_list, session->username);
            if (!acc) {
                /* Trường hợp 1.5: Tài khoản không tồn tại */
                printf("[Server] [%s:%d] Account '%s' not found in database -> Sending '%s'\n",
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                       session->username, MSG_NOT_OK);
                fflush(stdout);

                session->state = STATE_WAIT_USER;
                sendto(server_sock, MSG_NOT_OK, strlen(MSG_NOT_OK), 0,
                       (struct sockaddr *)&client_addr, sin_size);
            } else if (acc->status == STATUS_BLOCKED) {
                /* Trường hợp 1.4: Tài khoản bị khóa hoặc chưa kích hoạt */
                printf("[Server] [%s:%d] Account '%s' is blocked/inactive (status = 0) -> Sending '%s'\n",
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                       session->username, MSG_ACCOUNT_NOT_READY);
                fflush(stdout);

                session->state = STATE_WAIT_USER;
                sendto(server_sock, MSG_ACCOUNT_NOT_READY, strlen(MSG_ACCOUNT_NOT_READY), 0,
                       (struct sockaddr *)&client_addr, sin_size);
            } else if (strcmp(acc->password, buff) == 0) {
                /* Trường hợp 1.1: Đăng nhập đúng */
                acc->failed_attempts = 0;
                session->state = STATE_LOGGED_IN;

                printf("[Server] [%s:%d] Account '%s' login SUCCESSFUL -> Sending '%s'\n",
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                       session->username, MSG_OK);
                fflush(stdout);

                sendto(server_sock, MSG_OK, strlen(MSG_OK), 0,
                       (struct sockaddr *)&client_addr, sin_size);
            } else {
                /* Trường hợp 1.2 & 1.3: Sai mật khẩu */
                acc->failed_attempts++;
                if (acc->failed_attempts >= MAX_FAILED_ATTEMPTS) {
                    /* Trường hợp 1.3: Đạt ngưỡng sai 3 lần liên tiếp -> Khóa tài khoản */
                    acc->status = STATUS_BLOCKED;
                    save_accounts(DEFAULT_ACCOUNT_FILE, account_list);
                    session->state = STATE_WAIT_USER;

                    printf("[Server] [%s:%d] Account '%s' failed password 3 times consecutive -> BLOCKED and saved to %s -> Sending '%s'\n",
                           inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                           session->username, DEFAULT_ACCOUNT_FILE, MSG_ACCOUNT_BLOCKED);
                    fflush(stdout);

                    sendto(server_sock, MSG_ACCOUNT_BLOCKED, strlen(MSG_ACCOUNT_BLOCKED), 0,
                           (struct sockaddr *)&client_addr, sin_size);
                } else {
                    /* Trường hợp 1.2: Sai mật khẩu lần 1 hoặc 2 */
                    printf("[Server] [%s:%d] Account '%s' wrong password (attempt %d/%d) -> Sending '%s'\n",
                           inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                           session->username, acc->failed_attempts, MAX_FAILED_ATTEMPTS, MSG_NOT_OK);
                    fflush(stdout);

                    session->state = STATE_WAIT_USER;
                    sendto(server_sock, MSG_NOT_OK, strlen(MSG_NOT_OK), 0,
                           (struct sockaddr *)&client_addr, sin_size);
                }
            }
        } else if (session->state == STATE_LOGGED_IN) {
            if (strcmp(buff, CMD_BYE) == 0 || strlen(buff) == 0) {
                char bye_msg[BUFFER_SIZE];
                snprintf(bye_msg, sizeof(bye_msg), "%s%s", MSG_GOODBYE_PREFIX, session->username);

                printf("[Server] [%s:%d] User '%s' requested logout -> Sending '%s'\n",
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                       session->username, bye_msg);
                fflush(stdout);

                sendto(server_sock, bye_msg, strlen(bye_msg), 0,
                       (struct sockaddr *)&client_addr, sin_size);

                session->active = 0;
                session->state = STATE_WAIT_USER;
                session->username[0] = '\0';
            } else if (!is_alphanumeric_str(buff)) {
                printf("[Server] [%s:%d] User '%s' sent string with invalid characters -> Sending '%s'\n",
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                       session->username, MSG_ERROR);
                fflush(stdout);

                sendto(server_sock, MSG_ERROR, strlen(MSG_ERROR), 0,
                       (struct sockaddr *)&client_addr, sin_size);
            } else {
                char hex_hash[65];
                sha256_hash_string(buff, hex_hash);

                printf("[Server] [%s:%d] User '%s' hashed '%s' -> SHA256: %s\n",
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port),
                       session->username, buff, hex_hash);
                fflush(stdout);

                sendto(server_sock, hex_hash, strlen(hex_hash), 0,
                       (struct sockaddr *)&client_addr, sin_size);
            }
        }
    }

    free_accounts(account_list);
    close(server_sock);
    return 0;
}
