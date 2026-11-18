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
#define MAX_FILE_SIZE       (10 * 1024 * 1024) /* Gioi han dung luong tep < 10 MB */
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
 * @brief Gui toan bo du lieu qua TCP socket cho den khi du so byte yeu cau.
 *
 * Do send() co the chi gui mot phan buffer (partial write), ham nay lap lai
 * send() va bo qua EINTR cho den khi gui het du lieu hoac gap loi.
 *
 * @param[in] socket_fd Socket descriptor dang ket noi.
 * @param[in] buffer Con tro vung nho chua du lieu can gui.
 * @param[in] length Tong so byte can gui di.
 * @return ssize_t Tong so byte da gui thanh cong, hoac -1 neu co loi mang.
 */
ssize_t send_all(int socket_fd, const void *buffer, size_t length);

/**
 * @brief Nhan du so byte yeu cau tu TCP socket.
 *
 * Lap lai recv() cho den khi nhan du length byte hoac ket noi bi dong/loi.
 *
 * @param[in] socket_fd Socket descriptor dang ket noi.
 * @param[out] buffer Vung nho luu du lieu nhan duoc.
 * @param[in] length So byte can nhan.
 * @return ssize_t So byte da nhan (> 0), 0 neu peer dong ket noi som, -1 neu loi.
 */
ssize_t recv_all(int socket_fd, void *buffer, size_t length);

/**
 * @brief Doc mot dong ket thuc bang '\n' tu TCP socket va loai bo '\r'.
 *
 * @param[in] socket_fd Socket descriptor dang ket noi.
 * @param[out] buffer Vung nho luu chuoi da loai bo '\r' va '\n'.
 * @param[in] max_length Kich thuoc toi da cua buffer (bao gom '\0').
 * @return ssize_t Tong so byte da doc tu socket, 0 neu EOF, -1 neu loi.
 */
ssize_t recv_line(int socket_fd, char *buffer, size_t max_length);

/**
 * @brief Kiem tra tinh hop le va chuyen doi chuoi cong sang so nguyen.
 *
 * @param[in] port_str Chuoi van ban nhap tu tham so dong lenh.
 * @param[out] out_port Con tro luu gia tri cong hop le (1 - 65535).
 * @return int 1 neu cong hop le, 0 neu khong hop le.
 */
int parse_and_validate_port(const char *port_str, int *out_port);

/**
 * @brief Kiem tra va chuyen doi chuoi dia chi IPv4 sang cau truc in_addr.
 *
 * @param[in] ip_str Chuoi dia chi IPv4 dang van ban.
 * @param[out] out_addr Con tro luu dia chi da chuyen doi bang inet_pton().
 * @return int 1 neu IPv4 hop le, 0 neu khong hop le.
 */
int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr);

/**
 * @brief Xoa cac ky tu '\r' va '\n' o cuoi chuoi.
 *
 * @param[in,out] text Chuoi can cat bo ky tu xuong dong.
 */
void trim_crlf(char *text);

/**
 * @brief Kiem tra chuoi ket thuc bang '\0' chi gom chu cai va chu so.
 *
 * @param[in] text Chuoi can kiem tra.
 * @return int 1 neu chuoi khac rong va chi gom alphanumeric, 0 neu nguoc lai.
 */
int is_alphanumeric_str(const char *text);

/**
 * @brief Kiem tra buffer do dai length chi gom chu cai (a-z, A-Z) va so (0-9).
 *
 * Dung thay is_alphanumeric_str() khi du lieu nhan tu socket chua chac ket thuc
 * bang '\0' hoac co byte '\0' xen giua.
 *
 * @param[in] buffer Con tro vung nho can kiem tra.
 * @param[in] length So byte can kiem tra.
 * @return int 1 neu length > 0 va tat ca byte la alphanumeric, 0 neu nguoc lai.
 */
int is_alphanumeric_buf(const char *buffer, size_t length);

/**
 * @brief Trich xuat ten tep goc tu duong dan day du (ho tro '/' va '\\').
 *
 * @param[in] filepath Duong dan tep dau vao.
 * @return const char* Con tro toi phan ten tep ben trong filepath.
 */
const char *extract_basename(const char *filepath);

/**
 * @brief Chuan hoa ten tep de tranh path traversal va ky tu gay loi shell.
 *
 * Chi giu lai cac ky tu [a-zA-Z0-9._-], thay ky tu khac bang '_'. Neu ten
 * rong hoac la "." / ".." thi thay bang "file.bin".
 *
 * @param[in] raw_name Ten tep tho nhan tu giao thuc.
 * @param[out] safe_name Buffer chua ten tep an toan.
 * @param[in] max_length Kich thuoc toi da cua safe_name (bao gom '\0').
 */
void sanitize_filename(const char *raw_name, char *safe_name, size_t max_length);

/**
 * @brief Kiem tra xem tep co phai tep van ban (text) hay tep nhi phan (binary).
 *
 * @param[in] filepath Duong dan tep can kiem tra.
 * @return int 1 neu la tep van ban (hoac rong), 0 neu la tep nhi phan/loi mo tep.
 */
int is_text_file(const char *filepath);

/**
 * @brief Tinh ma bam MD5 (dang chu hex in hoa) cho mot chuoi ky tu.
 *
 * @param[in] input_str Chuoi dau vao can bam.
 * @param[out] output_hex Buffer 33 byte luu ket qua MD5 hex in hoa.
 */
void md5_hash_string(const char *input_str, char output_hex[MD5_HEX_LEN]);

/**
 * @brief Tinh ma bam MD5 (dang chu hex in hoa) cho noi dung mot tep.
 *
 * @param[in] filepath Duong dan toi tep can bam.
 * @param[out] output_hex Buffer 33 byte luu ket qua MD5 hex in hoa.
 * @return int 1 neu tinh MD5 thanh cong, 0 neu that bai.
 */
int md5_hash_file(const char *filepath, char output_hex[MD5_HEX_LEN]);

/**
 * @brief Tach chuoi ma bam MD5 thanh hai chuoi rieng biet: chu cai va chu so.
 *
 * @param[in] md5_hex Chuoi ma bam MD5 hex.
 * @param[out] letters Buffer luu cac ky tu chu cai (theo dung thu tu xuat hien).
 * @param[out] digits Buffer luu cac ky tu chu so (theo dung thu tu xuat hien).
 */
void split_letters_and_digits(const char *md5_hex, char *letters, char *digits);

#endif /* PROTOCOL_H */
