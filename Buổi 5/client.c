/**
 * @file client.c
 * @brief UDP Client cho Bài tập tuần 5: Đăng nhập & Mã hóa mật khẩu SHA-256.
 * Học phần: IT4062 - Lập trình mạng
 * 
 * Kế thừa cấu trúc socket và xử lý tham số từ Buổi 4.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "protocol.h"

int main(int argc, char *argv[]) {
    /* Kiểm tra số lượng tham số dòng lệnh */
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <IPAddress> <PortNumber>\n", argv[0]);
        fprintf(stderr, "Example: %s 127.0.0.1 5500\n", argv[0]);
        return EXIT_FAILURE;
    }

    struct in_addr server_ip;
    if (!parse_and_validate_ip(argv[1], &server_ip)) {
        fprintf(stderr, "Error: Invalid IP address '%s'.\n", argv[1]);
        return EXIT_FAILURE;
    }

    int port = 0;
    if (!parse_and_validate_port(argv[2], &port)) {
        fprintf(stderr, "Error: Invalid port number '%s'. Port must be between %d and %d.\n",
                argv[2], MIN_PORT, MAX_PORT);
        return EXIT_FAILURE;
    }

    int client_sock;
    if ((client_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("Error creating UDP socket");
        return EXIT_FAILURE;
    }

    /* Thiết lập thời gian chờ nhận gói tin (5 giây) để tránh treo vô hạn */
    struct timeval timeout;
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
    if (setsockopt(client_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror("Error setting socket timeout");
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr = server_ip;

    char send_buf[BUFFER_SIZE];
    char recv_buf[BUFFER_SIZE];
    socklen_t addr_len = sizeof(server_addr);

    /* Vòng lặp đăng nhập */
    int is_logged_in = 0;

    while (!is_logged_in) {
        printf("username: ");
        fflush(stdout);

        if (fgets(send_buf, sizeof(send_buf), stdin) == NULL) {
            close(client_sock);
            return 0;
        }
        trim_crlf(send_buf);

        /* Nếu người dùng ấn Enter ngay, tiếp tục nhắc nhập lại */
        if (strlen(send_buf) == 0) {
            continue;
        }

        /* Gửi username */
        sendto(client_sock, send_buf, strlen(send_buf), 0,
               (struct sockaddr *)&server_addr, addr_len);

        /* Nhận yêu cầu mật khẩu ("Insert password") */
        int n = recvfrom(client_sock, recv_buf, BUFFER_SIZE - 1, 0,
                         (struct sockaddr *)&server_addr, &addr_len);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                fprintf(stderr, "Error receiving from server: Request timed out.\n");
            } else {
                perror("Error receiving from server");
            }
            close(client_sock);
            return EXIT_FAILURE;
        }
        recv_buf[n] = '\0';
        trim_crlf(recv_buf);

        /* Hiển thị phản hồi từ Server (thông điệp "Insert password") */
        printf("%s\n", recv_buf);
        fflush(stdout);

        /* Kiểm tra phản hồi có đúng là yêu cầu mật khẩu không */
        if (strcmp(recv_buf, MSG_INSERT_PASSWORD) != 0) {
            continue;
        }

        printf("password: ");
        fflush(stdout);

        if (fgets(send_buf, sizeof(send_buf), stdin) == NULL) {
            close(client_sock);
            return 0;
        }
        trim_crlf(send_buf);

        /* Gửi password */
        sendto(client_sock, send_buf, strlen(send_buf), 0,
               (struct sockaddr *)&server_addr, addr_len);

        /* Nhận kết quả xác thực */
        n = recvfrom(client_sock, recv_buf, BUFFER_SIZE - 1, 0,
                     (struct sockaddr *)&server_addr, &addr_len);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                fprintf(stderr, "Error receiving auth response: Request timed out.\n");
            } else {
                perror("Error receiving auth response");
            }
            close(client_sock);
            return EXIT_FAILURE;
        }
        recv_buf[n] = '\0';
        trim_crlf(recv_buf);

        printf("%s\n", recv_buf);
        fflush(stdout);

        if (strcmp(recv_buf, MSG_OK) == 0) {
            is_logged_in = 1;
        }
    }

    /* Vòng lặp sau khi đăng nhập thành công */
    while (1) {
        if (fgets(send_buf, sizeof(send_buf), stdin) == NULL) {
            /* Xử lý EOF (Ctrl+D) */
            sendto(client_sock, CMD_BYE, strlen(CMD_BYE), 0,
                   (struct sockaddr *)&server_addr, addr_len);
            int n = recvfrom(client_sock, recv_buf, BUFFER_SIZE - 1, 0,
                             (struct sockaddr *)&server_addr, &addr_len);
            if (n > 0) {
                recv_buf[n] = '\0';
                trim_crlf(recv_buf);
                printf("%s\n", recv_buf);
                fflush(stdout);
            }
            break;
        }

        trim_crlf(send_buf);

        /* Nhập xâu rỗng hoặc 'bye' để thoát */
        if (strlen(send_buf) == 0 || strcmp(send_buf, CMD_BYE) == 0) {
            sendto(client_sock, CMD_BYE, strlen(CMD_BYE), 0,
                   (struct sockaddr *)&server_addr, addr_len);
            int n = recvfrom(client_sock, recv_buf, BUFFER_SIZE - 1, 0,
                             (struct sockaddr *)&server_addr, &addr_len);
            if (n > 0) {
                recv_buf[n] = '\0';
                trim_crlf(recv_buf);
                printf("%s\n", recv_buf);
                fflush(stdout);
            }
            break;
        }

        /* Gửi chuỗi lên server để mã hóa */
        sendto(client_sock, send_buf, strlen(send_buf), 0,
               (struct sockaddr *)&server_addr, addr_len);

        int n = recvfrom(client_sock, recv_buf, BUFFER_SIZE - 1, 0,
                         (struct sockaddr *)&server_addr, &addr_len);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                fprintf(stderr, "Error receiving hash response: Request timed out.\n");
            } else {
                perror("Error receiving hash response");
            }
            break;
        }
        recv_buf[n] = '\0';
        trim_crlf(recv_buf);
        printf("%s\n", recv_buf);
        fflush(stdout);
    }

    close(client_sock);
    return 0;
}
