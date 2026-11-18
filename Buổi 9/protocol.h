/**
 * @file protocol.h
 * @brief Dinh nghia cac hang so giao thuc, cau truc va ham tien ich mang dung chung cho HW9.
 * Hoc phan: IT4062 - Lap trinh mang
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
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define CHUNK_SIZE          8192
#define BUFFER_SIZE         1024
#define MAX_FILE_SIZE       (10 * 1024 * 1024) /* 10 MB */
#define MIN_PORT            1
#define MAX_PORT            65535
#define RECEIVED_DIR        "received_files"

#define ERR_NON_ALPHANUMERIC "Error: String contains non-alphanumeric characters"

/* Ham socket gui/nhan dam bao du du lieu */
ssize_t send_all(int sockfd, const void *buf, size_t len);
ssize_t recv_all(int sockfd, void *buf, size_t len);
ssize_t recv_line(int sockfd, char *buf, size_t max_len);

/* Ham kiem tra hop le tham so va du lieu */
int parse_and_validate_port(const char *port_str, int *out_port);
int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr);
void trim_crlf(char *str);
int is_alphanumeric_str(const char *str);

/**
 * @brief Kiem tra buffer do dai len chi gom chu cai (a-z, A-Z) va chu so (0-9).
 *
 * Dung thay is_alphanumeric_str() khi du lieu nhan tu socket chua chac ket thuc
 * bang '\0' hoac co byte '\0' xen giua.
 *
 * @param[in] buf Con tro vung nho can kiem tra.
 * @param[in] len So byte can kiem tra.
 * @return int 1 neu len > 0 va tat ca byte la alphanumeric, 0 neu nguoc lai.
 */
int is_alphanumeric_buf(const char *buf, size_t len);

const char *extract_basename(const char *filepath);
int is_text_file(const char *filepath);

/* Ham bam MD5 bang lenh Linux md5sum qua popen */
void md5_hash_string(const char *str, char output_hex[33]);
int md5_hash_file(const char *filepath, char output_hex[33]);
void split_letters_and_digits(const char *md5_hex, char *letters, char *digits);

#endif /* PROTOCOL_H */
