/**
 * @file protocol.h
 * @brief Định nghĩa các hằng số giao thức và các hàm tiện ích mạng dùng chung cho HW5.
 * Học phần: IT4062 - Lập trình mạng
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUFFER_SIZE         1024
#define MIN_PORT            1
#define MAX_PORT            65535

#define DEFAULT_ACCOUNT_FILE "account.txt"

/* Các thông điệp giao thức theo đặc tả đề bài */
#define MSG_INSERT_PASSWORD     "Insert password"
#define MSG_OK                  "OK"
#define MSG_NOT_OK              "Not OK"
#define MSG_ACCOUNT_BLOCKED     "Account is blocked"
#define MSG_ACCOUNT_NOT_READY   "Account not ready"
#define MSG_ERROR               "Error"
#define CMD_BYE                 "bye"
#define MSG_GOODBYE_PREFIX      "Goodbye "

/**
 * @brief Kiểm tra tính hợp lệ của chuỗi cổng và chuyển sang số nguyên.
 * 
 * @param[in] port_str Chuỗi ký tự chứa số hiệu cổng.
 * @param[out] out_port Con trỏ lưu giá trị cổng nguyên sau khi kiểm tra.
 * @return int 1 nếu cổng hợp lệ (1 - 65535), 0 nếu không hợp lệ.
 */
int parse_and_validate_port(const char *port_str, int *out_port);

/**
 * @brief Kiểm tra tính hợp lệ của địa chỉ IPv4.
 * 
 * @param[in] ip_str Chuỗi ký tự chứa địa chỉ IPv4.
 * @param[out] out_addr Con trỏ lưu cấu trúc in_addr nếu hợp lệ.
 * @return int 1 nếu địa chỉ hợp lệ, 0 nếu không hợp lệ.
 */
int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr);

/**
 * @brief Loại bỏ các ký tự xuống dòng (\r, \n) ở cuối chuỗi.
 * 
 * @param[in,out] str Chuỗi ký tự cần xử lý.
 */
void trim_crlf(char *str);

/**
 * @brief Kiểm tra chuỗi chỉ chứa các ký tự chữ cái và chữ số ([a-zA-Z0-9]).
 * 
 * @param[in] str Chuỗi ký tự cần kiểm tra.
 * @return int 1 nếu toàn bộ ký tự là alphanumeric (và không rỗng), 0 nếu chứa ký tự khác.
 */
int is_alphanumeric_str(const char *str);

/**
 * @brief So sánh hai cấu trúc sockaddr_in xem có cùng địa chỉ IP và Port hay không.
 * 
 * @param[in] addr_a Địa chỉ thứ nhất.
 * @param[in] addr_b Địa chỉ thứ hai.
 * @return int 1 nếu trùng IP và Port, 0 nếu khác nhau.
 */
int are_sockaddrs_equal(const struct sockaddr_in *addr_a, const struct sockaddr_in *addr_b);

/**
 * @brief Tính toán mã băm SHA-256 cho chuỗi ký tự bằng tiện ích hệ thống sha256sum.
 * 
 * @param[in] str Chuỗi ký tự đầu vào (chỉ gồm [a-zA-Z0-9]).
 * @param[out] output_hex Bộ đệm tối thiểu 65 bytes nhận chuỗi hexa 64 ký tự viết thường và null.
 */
void sha256_hash_string(const char *str, char output_hex[65]);

#endif /* PROTOCOL_H */
