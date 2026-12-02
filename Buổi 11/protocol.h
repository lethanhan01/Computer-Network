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

#define CHUNK_SIZE           8192
#define BUFFER_SIZE          1024
#define MAX_FILE_SIZE        (10 * 1024 * 1024)
#define MIN_PORT             1
#define MAX_PORT             65535
#define MD5_HEX_LEN          33
#define MAX_STR_CMD_BUF      4096
#define SAFE_FILENAME_MAX    200
#define RECEIVED_DIR         "received_files"
#define ERROR_PREFIX         "Error:"
#define ERR_NON_ALPHANUMERIC \
    "Error: String contains non-alphanumeric characters"

/**
 * @brief Phan tich chuoi so nguyen khong am trong khoang [min_val, max_val].
 * @param[in] text Chuoi so dau vao.
 * @param[in] min_val Gia tri nho nhat hop le.
 * @param[in] max_val Gia tri lon nhat hop le.
 * @param[out] out_val Gia tri sau khi phan tich thanh cong.
 * @return int 1 neu hop le, 0 neu khong hop le.
 */
int parse_long_range(const char *text, long min_val, long max_val,
                     long *out_val);

/**
 * @brief Xoa cac ky tu '\r' va '\n' o cuoi chuoi.
 * @param[in,out] text Chuoi can cat bo ky tu xuong dong.
 */
void trim_crlf(char *text);

/**
 * @brief Trich xuat ten tep goc tu duong dan ('/' hoac '\\').
 * @param[in] filepath Duong dan tep dau vao.
 * @return const char* Con tro toi ten tep ben trong filepath.
 */
const char *extract_basename(const char *filepath);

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
