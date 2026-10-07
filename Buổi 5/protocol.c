/**
 * @file protocol.c
 * @brief Hiện thực các hàm tiện ích kiểm tra địa chỉ, cổng và xử lý chuỗi cho HW5.
 * Học phần: IT4062 - Lập trình mạng
 */

#include "protocol.h"

int parse_and_validate_port(const char *port_str, int *out_port) {
    if (port_str == NULL || *port_str == '\0') {
        return 0;
    }
    char *end_ptr = NULL;
    errno = 0;
    long val = strtol(port_str, &end_ptr, 10);
    if (errno != 0 || *end_ptr != '\0' || val < MIN_PORT || val > MAX_PORT) {
        return 0;
    }
    if (out_port != NULL) {
        *out_port = (int)val;
    }
    return 1;
}

int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr) {
    if (ip_str == NULL || *ip_str == '\0') {
        return 0;
    }
    if (inet_pton(AF_INET, ip_str, out_addr) <= 0) {
        return 0;
    }
    return 1;
}

void trim_crlf(char *str) {
    if (str == NULL) {
        return;
    }
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[len - 1] = '\0';
        len--;
    }
}

int is_alphanumeric_str(const char *str) {
    if (str == NULL || *str == '\0') {
        return 0;
    }
    for (size_t i = 0; str[i] != '\0'; i++) {
        if (!isalnum((unsigned char)str[i])) {
            return 0;
        }
    }
    return 1;
}

int are_sockaddrs_equal(const struct sockaddr_in *addr_a, const struct sockaddr_in *addr_b) {
    if (addr_a == NULL || addr_b == NULL) {
        return 0;
    }
    return (addr_a->sin_family == addr_b->sin_family &&
            addr_a->sin_port == addr_b->sin_port &&
            addr_a->sin_addr.s_addr == addr_b->sin_addr.s_addr);
}

void sha256_hash_string(const char *str, char output_hex[65]) {
    if (str == NULL || output_hex == NULL) {
        if (output_hex != NULL) {
            output_hex[0] = '\0';
        }
        return;
    }

    char cmd[256];
    snprintf(cmd, sizeof(cmd), "printf '%%s' '%s' | sha256sum", str);

    FILE *fp = popen(cmd, "r");
    if (fp != NULL) {
        if (fscanf(fp, "%64s", output_hex) != 1) {
            output_hex[0] = '\0';
        }
        pclose(fp);
    } else {
        output_hex[0] = '\0';
    }
}
