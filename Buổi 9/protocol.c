#include "protocol.h"

ssize_t send_all(int socket_fd, const void *buffer, size_t length) {
    size_t total_sent = 0;
    const char *byte_ptr = (const char *)buffer;

    while (total_sent < length) {
        ssize_t bytes_sent = send(socket_fd, byte_ptr + total_sent,
                                  length - total_sent, 0);
        if (bytes_sent <= 0) {
            /* Thu lai neu system call bi ngat boi tin hieu (EINTR) */
            if (bytes_sent < 0 && errno == EINTR) {
                continue;
            }
            return -1;
        }
        total_sent += (size_t)bytes_sent;
    }
    return (ssize_t)total_sent;
}

ssize_t recv_all(int socket_fd, void *buffer, size_t length) {
    size_t total_received = 0;
    char *byte_ptr = (char *)buffer;

    while (total_received < length) {
        ssize_t bytes_received = recv(socket_fd, byte_ptr + total_received,
                                      length - total_received, 0);
        if (bytes_received <= 0) {
            if (bytes_received < 0 && errno == EINTR) {
                continue;
            }
            return (total_received == 0) ? bytes_received
                                         : (ssize_t)total_received;
        }
        total_received += (size_t)bytes_received;
    }
    return (ssize_t)total_received;
}

ssize_t recv_line(int socket_fd, char *buffer, size_t max_length) {
    if (max_length == 0 || buffer == NULL) {
        return -1;
    }

    size_t char_count = 0;
    size_t total_bytes = 0;
    char current_char = '\0';

    while (char_count + 1 < max_length) {
        ssize_t bytes_received = recv(socket_fd, &current_char, 1, 0);
        if (bytes_received <= 0) {
            if (bytes_received < 0 && errno == EINTR) {
                continue;
            }
            /* Chi bao EOF/loi neu chua doc duoc byte nao cua dong hien tai */
            if (total_bytes == 0) {
                return bytes_received;
            }
            break;
        }

        total_bytes++;
        if (current_char == '\n') {
            break;
        }
        if (current_char != '\r') {
            buffer[char_count++] = current_char;
        }
    }

    buffer[char_count] = '\0';
    return (ssize_t)total_bytes;
}

int parse_and_validate_port(const char *port_str, int *out_port) {
    if (port_str == NULL || out_port == NULL || *port_str == '\0') {
        return 0;
    }

    char *end_ptr = NULL;
    errno = 0;
    long parsed_port = strtol(port_str, &end_ptr, 10);
    if (errno != 0 || end_ptr == port_str || *end_ptr != '\0') {
        return 0;
    }
    if (parsed_port < MIN_PORT || parsed_port > MAX_PORT) {
        return 0;
    }

    *out_port = (int)parsed_port;
    return 1;
}

int parse_and_validate_ip(const char *ip_str, struct in_addr *out_addr) {
    if (ip_str == NULL || out_addr == NULL) {
        return 0;
    }
    if (inet_pton(AF_INET, ip_str, out_addr) <= 0) {
        return 0;
    }
    return 1;
}

void trim_crlf(char *text) {
    if (text == NULL) {
        return;
    }
    size_t length = strlen(text);
    while (length > 0 &&
           (text[length - 1] == '\r' || text[length - 1] == '\n')) {
        text[--length] = '\0';
    }
}

int is_alphanumeric_str(const char *text) {
    if (text == NULL || *text == '\0') {
        return 0;
    }
    for (int i = 0; text[i] != '\0'; i++) {
        if (!isalnum((unsigned char)text[i])) {
            return 0;
        }
    }
    return 1;
}

int is_alphanumeric_buf(const char *buffer, size_t length) {
    if (buffer == NULL || length == 0) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        if (!isalnum((unsigned char)buffer[i])) {
            return 0;
        }
    }
    return 1;
}

const char *extract_basename(const char *filepath) {
    if (filepath == NULL) {
        return "";
    }
    const char *last_slash = strrchr(filepath, '/');
    const char *last_backslash = strrchr(filepath, '\\');
    const char *base_ptr = filepath;

    if (last_slash != NULL && last_slash >= base_ptr) {
        base_ptr = last_slash + 1;
    }
    if (last_backslash != NULL && last_backslash >= base_ptr) {
        base_ptr = last_backslash + 1;
    }
    return base_ptr;
}

void sanitize_filename(const char *raw_name, char *safe_name,
                       size_t max_length) {
    if (safe_name == NULL || max_length == 0) {
        return;
    }

    const char *base_name = extract_basename(raw_name);
    size_t write_idx = 0;

    if (base_name != NULL) {
        for (size_t i = 0;
             base_name[i] != '\0' && write_idx + 1 < max_length; i++) {
            unsigned char ch_val = (unsigned char)base_name[i];
            if (isalnum(ch_val) || ch_val == '.' || ch_val == '_' ||
                ch_val == '-') {
                safe_name[write_idx++] = (char)ch_val;
            } else {
                /* Thay ky tu la/nhay don bang '_' de an toan khi luu va goi md5sum */
                safe_name[write_idx++] = '_';
            }
        }
    }
    safe_name[write_idx] = '\0';

    if (safe_name[0] == '\0' || strcmp(safe_name, ".") == 0 ||
        strcmp(safe_name, "..") == 0) {
        snprintf(safe_name, max_length, "%s", "file.bin");
    }
}

int is_text_file(const char *filepath) {
    FILE *file_ptr = fopen(filepath, "rb");
    if (file_ptr == NULL) {
        return 0;
    }

    unsigned char probe_buf[TEXT_PROBE_BYTES];
    size_t bytes_read = fread(probe_buf, 1, sizeof(probe_buf), file_ptr);
    if (fclose(file_ptr) != 0) {
        return 0;
    }

    /* Tep rong duoc xem la tep van ban hop le */
    if (bytes_read == 0) {
        return 1;
    }

    size_t non_printable_count = 0;
    for (size_t i = 0; i < bytes_read; i++) {
        if (probe_buf[i] == '\0') {
            /* Tep chua byte null chac chan la tep nhi phan */
            return 0;
        }
        if (!isprint(probe_buf[i]) && !isspace(probe_buf[i])) {
            non_printable_count++;
        }
    }

    /* Vuot qua 5% ky tu dieu khien khong in duoc -> coi la tep nhi phan */
    if (non_printable_count * TEXT_NONPRINT_RATIO > bytes_read) {
        return 0;
    }
    return 1;
}

static void normalize_md5_uppercase(char output_hex[MD5_HEX_LEN]) {
    for (int i = 0; output_hex[i] != '\0' && i < MD5_HEX_LEN - 1; i++) {
        output_hex[i] = (char)toupper((unsigned char)output_hex[i]);
    }
    output_hex[MD5_HEX_LEN - 1] = '\0';
}

void md5_hash_string(const char *input_str, char output_hex[MD5_HEX_LEN]) {
    if (output_hex == NULL) {
        return;
    }
    output_hex[0] = '\0';
    if (input_str == NULL) {
        return;
    }

    /* shortcut: popen/md5sum khong ho tro dau nhay don va gioi han boi MAX_STR_CMD_BUF */
    if (strchr(input_str, '\'') != NULL) {
        return;
    }

    char cmd_buf[MAX_STR_CMD_BUF];
    int written = snprintf(cmd_buf, sizeof(cmd_buf),
                           "printf '%%s' '%s' | md5sum", input_str);
    if (written < 0 || (size_t)written >= sizeof(cmd_buf)) {
        return;
    }

    FILE *pipe_ptr = popen(cmd_buf, "r");
    if (pipe_ptr == NULL) {
        return;
    }

    int scan_count = fscanf(pipe_ptr, "%32s", output_hex);
    int exit_status = pclose(pipe_ptr);
    if (scan_count == 1 && exit_status == 0) {
        normalize_md5_uppercase(output_hex);
    } else {
        output_hex[0] = '\0';
    }
}

int md5_hash_file(const char *filepath, char output_hex[MD5_HEX_LEN]) {
    if (output_hex == NULL) {
        return 0;
    }
    output_hex[0] = '\0';
    if (filepath == NULL || strchr(filepath, '\'') != NULL) {
        return 0;
    }

    /* shortcut: popen/md5sum khong ho tro filepath co dau nhay don */
    char cmd_buf[MAX_STR_CMD_BUF];
    int written = snprintf(cmd_buf, sizeof(cmd_buf),
                           "md5sum '%s' 2>/dev/null", filepath);
    if (written < 0 || (size_t)written >= sizeof(cmd_buf)) {
        return 0;
    }

    FILE *pipe_ptr = popen(cmd_buf, "r");
    if (pipe_ptr == NULL) {
        return 0;
    }

    int scan_count = fscanf(pipe_ptr, "%32s", output_hex);
    int exit_status = pclose(pipe_ptr);
    if (scan_count == 1 && exit_status == 0) {
        normalize_md5_uppercase(output_hex);
        return 1;
    }

    output_hex[0] = '\0';
    return 0;
}

void split_letters_and_digits(const char *md5_hex, char *letters,
                              char *digits) {
    if (letters == NULL || digits == NULL) {
        return;
    }

    int letter_index = 0;
    int digit_index = 0;
    if (md5_hex != NULL) {
        for (int i = 0; md5_hex[i] != '\0'; i++) {
            if (isalpha((unsigned char)md5_hex[i])) {
                letters[letter_index++] = md5_hex[i];
            } else if (isdigit((unsigned char)md5_hex[i])) {
                digits[digit_index++] = md5_hex[i];
            }
        }
    }

    letters[letter_index] = '\0';
    digits[digit_index] = '\0';
}
