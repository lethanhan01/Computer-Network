#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define CHUNK_SIZE          8192
#define BUFFER_SIZE         1024
#define MAX_FILE_SIZE       (10 * 1024 * 1024)
#define MIN_PORT            1
#define MAX_PORT            65535
#define MD5_HEX_LEN         33
#define MAX_STR_CMD_BUF     4096
#define SAFE_FILENAME_MAX   200
#define TEXT_PROBE_BYTES    4096
#define TEXT_NONPRINT_RATIO 20
#define RECEIVED_DIR        "received_files"

#define ERROR_PREFIX        "Error:"
#define ERR_NON_ALPHANUMERIC \
    "Error: String contains non-alphanumeric characters"

/**
 * @brief Gui du so byte yeu cau qua TCP socket (xu ly partial write/EINTR).
 * @param[in] socket_fd Socket descriptor dang ket noi.
 * @param[in] buffer Vung nho du lieu can gui.
 * @param[in] length So byte can gui.
 * @return ssize_t Tong so byte da gui, hoac -1 neu loi mang.
 */
ssize_t send_all(int socket_fd, const void *buffer, size_t length);

/**
 * @brief Doc mot dong ket thuc '\n' tu TCP socket va bo '\r'.
 * @param[in] socket_fd Socket descriptor dang ket noi.
 * @param[out] buffer Vung nho luu chuoi ket qua.
 * @param[in] max_length Kich thuoc toi da cua buffer (gom '\0').
 * @return ssize_t So byte da doc, 0 neu EOF, -1 neu loi.
 */
ssize_t recv_line(int socket_fd, char *buffer, size_t max_length);

/**
 * @brief Xac thuc va chuyen chuoi cong sang so nguyen (1 - 65535).
 * @param[in] port_str Chuoi cong dau vao.
 * @param[out] out_port Gia tri cong sau khi hop le.
 * @return int 1 neu hop le, 0 neu khong hop le.
 */
int parse_and_validate_port(const char *port_str, int *out_port);

/**
 * @brief Xac thuc va chuyen dia chi IPv4 van ban sang struct in_addr.
 * @param[in] ip_str Chuoi dia chi IPv4.
 * @param[out] out_addr Cau truc in_addr ket qua.
 * @return int 1 neu hop le, 0 neu khong hop le.
 */
int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr);

/**
 * @brief Xoa cac ky tu '\r' va '\n' o cuoi chuoi.
 * @param[in,out] text Chuoi can cat bo ky tu xuong dong.
 */
void trim_crlf(char *text);

/**
 * @brief Kiem tra buffer do dai length chi gom chu cai va chu so.
 * @param[in] buffer Vung nho can kiem tra (co the chua '\0' xen giua).
 * @param[in] length So byte can kiem tra.
 * @return int 1 neu length > 0 va tat ca byte la alphanumeric, 0 neu nguoc lai.
 */
int is_alphanumeric_buf(const char *buffer, size_t length);

/**
 * @brief Trich xuat ten tep goc tu duong dan ('/' hoac '\\').
 * @param[in] filepath Duong dan tep dau vao.
 * @return const char* Con tro toi ten tep ben trong filepath.
 */
const char *extract_basename(const char *filepath);

/**
 * @brief Chuan hoa ten tep ve [a-zA-Z0-9._-] de tranh path traversal/loi shell.
 * @param[in] raw_name Ten tep tho nhan tu giao thuc.
 * @param[out] safe_name Buffer chua ten tep an toan.
 * @param[in] max_length Kich thuoc toi da cua safe_name (gom '\0').
 */
void sanitize_filename(const char *raw_name, char *safe_name, size_t max_length);

/**
 * @brief Kiem tra tep la van ban (text) hay nhi phan (binary).
 * @param[in] filepath Duong dan tep can kiem tra.
 * @return int 1 neu la text (hoac rong), 0 neu la binary hoac loi doc.
 */
int is_text_file(const char *filepath);

/**
 * @brief Tinh ma bam MD5 hex in hoa cho chuoi ky tu.
 * @param[in] input_str Chuoi dau vao.
 * @param[out] output_hex Buffer 33 byte luu ket qua MD5.
 */
void md5_hash_string(const char *input_str, char output_hex[MD5_HEX_LEN]);

/**
 * @brief Tinh ma bam MD5 hex in hoa cho noi dung mot tep.
 * @param[in] filepath Duong dan tep can bam.
 * @param[out] output_hex Buffer 33 byte luu ket qua MD5.
 * @return int 1 neu thanh cong, 0 neu that bai.
 */
int md5_hash_file(const char *filepath, char output_hex[MD5_HEX_LEN]);

/**
 * @brief Tach ma bam MD5 thanh hai chuoi chu cai va chu so theo thu tu.
 * @param[in] md5_hex Chuoi MD5 hex dau vao.
 * @param[out] letters Buffer luu cac ky tu chu cai.
 * @param[out] digits Buffer luu cac ky tu chu so.
 */
void split_letters_and_digits(const char *md5_hex, char *letters, char *digits);

#endif /* PROTOCOL_H */
