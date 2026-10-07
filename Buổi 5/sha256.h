/**
 * @file sha256.h
 * @brief Định nghĩa cấu trúc và giao diện hàm băm SHA-256 chuẩn FIPS 180-2 thuần C.
 * Học phần: IT4062 - Lập trình mạng
 */

#ifndef SHA256_H
#define SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t  data[64];
    uint32_t datalen;
    uint64_t bitlen;
    uint32_t state[8];
} SHA256_CTX;

/**
 * @brief Khởi tạo ngữ cảnh băm SHA-256.
 * 
 * @param[out] ctx Con trỏ cấu trúc ngữ cảnh SHA256_CTX.
 */
void sha256_init(SHA256_CTX *ctx);

/**
 * @brief Cập nhật dữ liệu vào ngữ cảnh SHA-256.
 * 
 * @param[in,out] ctx Con trỏ ngữ cảnh SHA256_CTX.
 * @param[in] data Mảng byte dữ liệu đầu vào.
 * @param[in] len Độ dài dữ liệu (số bytes).
 */
void sha256_update(SHA256_CTX *ctx, const uint8_t data[], size_t len);

/**
 * @brief Hoàn tất tính toán và xuất mã băm SHA-256 (32 bytes nhị phân).
 * 
 * @param[in,out] ctx Con trỏ ngữ cảnh SHA256_CTX.
 * @param[out] hash Bộ đệm 32 bytes chứa kết quả băm.
 */
void sha256_final(SHA256_CTX *ctx, uint8_t hash[32]);

/**
 * @brief Tiện ích tính nhanh mã băm SHA-256 cho chuỗi ký tự và trả về chuỗi hexa 64 ký tự viết thường.
 * 
 * @param[in] str Chuỗi đầu vào (kết thúc bằng '\0').
 * @param[out] output_hex Bộ đệm tối thiểu 65 bytes nhận chuỗi hexa và ký tự null '\0'.
 */
void sha256_hash_string(const char *str, char output_hex[65]);

#endif /* SHA256_H */
