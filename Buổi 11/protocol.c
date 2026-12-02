#include "protocol.h"

int parse_long_range(const char *text, long min_val, long max_val,
                     long *out_val) {
    if (text == NULL || !isdigit((unsigned char)*text)) {
        return 0;
    }
    char *end_ptr = NULL;
    errno = 0;
    long parsed = strtol(text, &end_ptr, 10);
    if (errno != 0 || end_ptr == text || *end_ptr != '\0' ||
        parsed < min_val || parsed > max_val) {
        return 0;
    }
    *out_val = parsed;
    return 1;
}

void trim_crlf(char *text) {
    size_t len = strlen(text);
    while (len > 0 && (text[len - 1] == '\r' || text[len - 1] == '\n')) {
        len--;
        text[len] = '\0';
    }
}

const char *extract_basename(const char *filepath) {
    const char *base_ptr = filepath;
    for (const char *cursor = filepath; *cursor != '\0'; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            base_ptr = cursor + 1;
        }
    }
    return base_ptr;
}

/* Chay lenh md5sum qua popen() va chuan hoa ket qua hex in hoa */
static int run_md5_command(const char *cmd_buf,
                           char output_hex[MD5_HEX_LEN]) {
    FILE *pipe_ptr = popen(cmd_buf, "r");
    if (pipe_ptr == NULL) {
        return 0;
    }
    int scan_count = fscanf(pipe_ptr, "%32s", output_hex);
    int close_status = pclose(pipe_ptr);
    if (close_status != 0 || scan_count != 1) {
        output_hex[0] = '\0';
        return 0;
    }
    for (int i = 0; output_hex[i] != '\0'; i++) {
        output_hex[i] = (char)toupper((unsigned char)output_hex[i]);
    }
    return 1;
}

void md5_hash_string(const char *input_str, char output_hex[MD5_HEX_LEN]) {
    output_hex[0] = '\0';
    /* shortcut: popen/md5sum khong ho tro nhay don va gioi han MAX_STR_CMD_BUF */
    if (strchr(input_str, '\'') != NULL) {
        return;
    }
    char cmd_buf[MAX_STR_CMD_BUF];
    int written = snprintf(cmd_buf, sizeof(cmd_buf),
                           "printf '%%s' '%s' | md5sum", input_str);
    if (written >= 0 && (size_t)written < sizeof(cmd_buf)) {
        run_md5_command(cmd_buf, output_hex);
    }
}

int md5_hash_file(const char *filepath, char output_hex[MD5_HEX_LEN]) {
    output_hex[0] = '\0';
    /* shortcut: popen/md5sum khong ho tro duong dan co dau nhay don */
    if (strchr(filepath, '\'') != NULL) {
        return 0;
    }
    char cmd_buf[MAX_STR_CMD_BUF];
    int written = snprintf(cmd_buf, sizeof(cmd_buf),
                           "md5sum '%s' 2>/dev/null", filepath);
    if (written < 0 || (size_t)written >= sizeof(cmd_buf)) {
        return 0;
    }
    return run_md5_command(cmd_buf, output_hex);
}

void split_letters_and_digits(const char *md5_hex, char *letters,
                              char *digits) {
    int letter_idx = 0;
    int digit_idx = 0;
    for (int i = 0; md5_hex[i] != '\0'; i++) {
        if (isalpha((unsigned char)md5_hex[i])) {
            letters[letter_idx] = md5_hex[i];
            letter_idx++;
        } else if (isdigit((unsigned char)md5_hex[i])) {
            digits[digit_idx] = md5_hex[i];
            digit_idx++;
        }
    }
    letters[letter_idx] = '\0';
    digits[digit_idx] = '\0';
}
