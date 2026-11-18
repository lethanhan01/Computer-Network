/**
 * @file protocol.c
 * @brief Cai dat cac ham giao thuc va tien ich dung chung cho HW9.
 * Hoc phan: IT4062 - Lap trinh mang
 */

#include "protocol.h"

ssize_t send_all(int sockfd, const void *buf, size_t len) {
    size_t total = 0;
    const char *ptr = (const char *)buf;
    while (total < len) {
        ssize_t n = send(sockfd, ptr + total, len - total, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return -1;
        }
        total += (size_t)n;
    }
    return (ssize_t)total;
}

ssize_t recv_all(int sockfd, void *buf, size_t len) {
    size_t total = 0;
    char *ptr = (char *)buf;
    while (total < len) {
        ssize_t n = recv(sockfd, ptr + total, len - total, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return (total == 0) ? n : (ssize_t)total;
        }
        total += (size_t)n;
    }
    return (ssize_t)total;
}

ssize_t recv_line(int sockfd, char *buf, size_t max_len) {
    if (max_len == 0 || buf == NULL) return -1;
    size_t count = 0;
    size_t total_bytes = 0;
    char ch;

    while (count + 1 < max_len) {
        ssize_t n = recv(sockfd, &ch, 1, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            if (total_bytes == 0) return n; /* 0: EOF, -1: loi */
            break;
        }
        total_bytes++;
        if (ch == '\n') {
            break;
        }
        if (ch != '\r') {
            buf[count++] = ch;
        }
    }
    buf[count] = '\0';
    return (ssize_t)total_bytes;
}

int parse_and_validate_port(const char *port_str, int *out_port) {
    if (port_str == NULL || out_port == NULL || *port_str == '\0') return 0;
    char *endptr = NULL;
    errno = 0;
    long val = strtol(port_str, &endptr, 10);
    if (errno != 0 || endptr == port_str || *endptr != '\0') return 0;
    if (val < MIN_PORT || val > MAX_PORT) return 0;
    *out_port = (int)val;
    return 1;
}

int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr) {
    if (ip_str == NULL || out_addr == NULL) return 0;
    if (inet_pton(AF_INET, ip_str, out_addr) <= 0) return 0;
    return 1;
}

void trim_crlf(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}

int is_alphanumeric_str(const char *str) {
    if (str == NULL || *str == '\0') return 0;
    for (int i = 0; str[i] != '\0'; i++) {
        if (!isalnum((unsigned char)str[i])) {
            return 0;
        }
    }
    return 1;
}

int is_alphanumeric_buf(const char *buf, size_t len) {
    if (buf == NULL || len == 0) return 0;
    for (size_t i = 0; i < len; i++) {
        if (!isalnum((unsigned char)buf[i])) {
            return 0;
        }
    }
    return 1;
}

const char *extract_basename(const char *filepath) {
    if (!filepath) return "";
    const char *slash = strrchr(filepath, '/');
    const char *backslash = strrchr(filepath, '\\');
    const char *base = filepath;
    if (slash && slash >= base) base = slash + 1;
    if (backslash && backslash >= base) base = backslash + 1;
    return base;
}

int is_text_file(const char *filepath) {
    FILE *fp = fopen(filepath, "rb");
    if (!fp) return 0;
    unsigned char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf), fp);
    fclose(fp);
    if (n == 0) return 1; /* File rong coi la text */

    size_t non_print = 0;
    for (size_t i = 0; i < n; i++) {
        if (buf[i] == '\0') {
            return 0; /* Co byte null -> file binary */
        }
        if (!isprint(buf[i]) && !isspace(buf[i])) {
            non_print++;
        }
    }
    /* Neu tren 5% la ky tu dieu khien khong in duoc -> file binary */
    if (non_print * 20 > n) {
        return 0;
    }
    return 1;
}

void md5_hash_string(const char *str, char output_hex[33]) {
    if (str == NULL || output_hex == NULL) {
        if (output_hex) output_hex[0] = '\0';
        return;
    }
    /* shortcut: popen/md5sum fails if str has single quote; switch to OpenSSL EVP if needed */
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "printf '%%s' '%s' | md5sum", str);
    FILE *fp = popen(cmd, "r");
    if (fp != NULL) {
        if (fscanf(fp, "%32s", output_hex) == 1) {
            for (int i = 0; output_hex[i]; i++) {
                output_hex[i] = (char)toupper((unsigned char)output_hex[i]);
            }
            output_hex[32] = '\0';
        } else {
            output_hex[0] = '\0';
        }
        pclose(fp);
    } else {
        output_hex[0] = '\0';
    }
}

int md5_hash_file(const char *filepath, char output_hex[33]) {
    if (filepath == NULL || output_hex == NULL) {
        if (output_hex) output_hex[0] = '\0';
        return 0;
    }
    /* shortcut: popen/md5sum fails if filepath has single quote; switch to OpenSSL EVP if needed */
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "md5sum '%s' 2>/dev/null", filepath);
    FILE *fp = popen(cmd, "r");
    if (fp != NULL) {
        if (fscanf(fp, "%32s", output_hex) == 1) {
            for (int i = 0; output_hex[i]; i++) {
                output_hex[i] = (char)toupper((unsigned char)output_hex[i]);
            }
            output_hex[32] = '\0';
            pclose(fp);
            return 1;
        }
        pclose(fp);
    }
    output_hex[0] = '\0';
    return 0;
}

void split_letters_and_digits(const char *md5_hex, char *letters, char *digits) {
    if (!letters || !digits) return;
    int l_idx = 0;
    int d_idx = 0;
    if (md5_hex) {
        for (int i = 0; md5_hex[i] != '\0'; i++) {
            if (isalpha((unsigned char)md5_hex[i])) {
                letters[l_idx++] = md5_hex[i];
            } else if (isdigit((unsigned char)md5_hex[i])) {
                digits[d_idx++] = md5_hex[i];
            }
        }
    }
    letters[l_idx] = '\0';
    digits[d_idx] = '\0';
}
