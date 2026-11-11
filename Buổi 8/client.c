/*
 * client.c - Client chat TCP đa luồng (BÀI LÀM CỦA SINH VIÊN)
 *
 * Cú pháp: ./client IPAddress PortNumber
 *
 * Đã cung cấp sẵn: biến toàn cục, hàm say() (in + flush), tách token,
 * main() (kết nối, tạo luồng nhận, vòng lặp đọc stdin).
 *
 * SINH VIÊN PHẢI HOÀN THIỆN các hàm đánh dấu TODO. Xem đề bài, mục 3 và 5.
 * Ghi lên socket và in ra màn hình đều phải được khóa mutex.
 */
#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include "common.h"

static int g_fd = -1;
pthread_mutex_t g_wlock = PTHREAD_MUTEX_INITIALIZER;  /* khóa ghi socket */
static pthread_mutex_t g_plock = PTHREAD_MUTEX_INITIALIZER;  /* khóa in ra màn hình */

/* In một dòng và flush ngay (ĐÃ CUNG CẤP).
 * Lưu ý: khi bị chấm tự động, stdout là pipe nên phải flush sau mỗi dòng. */
static void say(const char *fmt, ...)
{
    va_list ap;

    pthread_mutex_lock(&g_plock);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
    pthread_mutex_unlock(&g_plock);
}

/* Tách token (ĐÃ CUNG CẤP). Trả 1 nếu có, 0 nếu hết, -1 nếu quá dài. */
int take_token(char **s, char *out, size_t cap)
{
    size_t n;

    while (**s == ' ')
        (*s)++;
    if (**s == '\0')
        return 0;
    n = strcspn(*s, " ");
    if (n >= cap)
        return -1;
    memcpy(out, *s, n);
    out[n] = '\0';
    *s += n;
    return 1;
}

/* Trả 1 nếu chỉ còn khoảng trắng (ĐÃ CUNG CẤP). */
int at_end(char *s)
{
    while (*s == ' ')
        s++;
    return *s == '\0';
}

/* ------------------------------------------------------------------ */
/* Gửi lệnh lên server                                                  */
/* ------------------------------------------------------------------ */

/* TODO 1: Gửi một frame lên server qua g_fd. Phải khóa g_wlock quanh send_msg().
 *   Trả 0 nếu thành công, -1 nếu lỗi. */
int send_cmd(const char *hdr, const void *body, size_t blen)
{
    int send_result;

    pthread_mutex_lock(&g_wlock);
    send_result = send_msg(g_fd, hdr, body, blen);
    pthread_mutex_unlock(&g_wlock);
    return send_result;
}

/* ------------------------------------------------------------------ */
/* Nhận và hiển thị frame từ server                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Kiểm tra chuỗi tên (người gửi hoặc tên file) an toàn, không chứa ký tự
 *        điều hướng thư mục ('/' hoặc '\\').
 *
 * @param[in] name    Chuỗi cần kiểm tra.
 * @param[in] max_len Độ dài tối đa cho phép.
 * @return int 1 nếu hợp lệ, 0 nếu không hợp lệ.
 */
static int is_safe_name(const char *name, size_t max_len)
{
    size_t len = strlen(name);

    if (len == 0 || len > max_len) {
        return 0;
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return 0;
    }
    return strchr(name, '/') == NULL && strchr(name, '\\') == NULL;
}

/* TODO 2: Xử lý một frame nhận được từ server (plain đã giải mã, hủy bằng caller).
 *   Dùng split_msg() để tách header và body, rồi nhận dạng header:
 *
 *   "OK <msg>"                       -> say("[OK] %s", msg)
 *   "ERR <code> <msg>"               -> say("[ERR %d] %s", code, msg)
 *   "MSG <from> <nội dung>"          -> say("[MSG] %s: %s", from, nội_dung)
 *   "FILE <from> <tên> <size>" + body-> ghi body vào downloads/<from>_<tên>
 *                                       (tạo thư mục downloads nếu chưa có, dùng
 *                                       mkdir(DOWNLOAD_DIR, 0755)), rồi
 *                                       say("[FILE] %s: %s (%zu bytes) -> %s",
 *                                           from, tên, size, đường_dẫn)
 *   Lỗi khác (không khớp, size không bằng độ dài body, ...): say("[ERR] ...").
 *
 *   Gợi ý: sscanf(header, "MSG %63s %n", from, &n) — %n cho biết vị trí bắt đầu
 *   nội dung tin nhắn. Đừng quên kiểm tra tên từ server không chứa '/' hoặc '\\'. */
void handle_incoming(unsigned char *plain, size_t plen)
{
    char header[MAX_HEADER_LEN + 1];
    const unsigned char *body = NULL;
    size_t blen = 0;
    char *cursor;

    if (split_msg(plain, plen, header, sizeof(header), &body, &blen) != 0) {
        say("[ERR] Frame tu server khong hop le");
        return;
    }

    if (strncmp(header, "OK ", 3) == 0) {
        say("[OK] %s", header + 3);
    } else if (strcmp(header, "OK") == 0) {
        say("[OK] ");
    } else if (strncmp(header, "ERR ", 4) == 0) {
        char code_str[16];
        char *endptr = NULL;
        long err_code;

        cursor = header + 4;
        if (take_token(&cursor, code_str, sizeof(code_str)) != 1) {
            say("[ERR] %s", header + 4);
            return;
        }
        err_code = strtol(code_str, &endptr, 10);
        if (*endptr != '\0') {
            say("[ERR] %s", header + 4);
            return;
        }
        while (*cursor == ' ') {
            cursor++;
        }
        say("[ERR %ld] %s", err_code, cursor);
    } else if (strncmp(header, "MSG ", 4) == 0) {
        char sender[MAX_USER_LEN + 1];

        cursor = header + 4;
        if (take_token(&cursor, sender, sizeof(sender)) != 1 || *cursor != ' ') {
            say("[ERR] Frame MSG sai dinh dang");
            return;
        }
        cursor++; /* Giữ nguyên nội dung tin nhắn sau đúng 1 dấu cách phân cách */
        say("[MSG] %s: %s", sender, cursor);
    } else if (strncmp(header, "FILE ", 5) == 0) {
        char sender[MAX_USER_LEN + 1];
        char filename[MAX_FNAME_LEN + 1];
        char size_str[32];
        char save_path[512];
        char *endptr = NULL;
        unsigned long long declared_size;
        FILE *out_fp;

        cursor = header + 5;
        if (take_token(&cursor, sender, sizeof(sender)) != 1 ||
            take_token(&cursor, filename, sizeof(filename)) != 1 ||
            take_token(&cursor, size_str, sizeof(size_str)) != 1 ||
            !at_end(cursor)) {
            say("[ERR] Frame FILE sai dinh dang");
            return;
        }
        /* Chống path traversal: từ chối tên chứa '/' hoặc '\\' từ phía gửi */
        if (!is_safe_name(sender, MAX_USER_LEN) || !is_safe_name(filename, MAX_FNAME_LEN)) {
            say("[ERR] Ten nguoi gui hoac ten file khong an toan");
            return;
        }
        declared_size = strtoull(size_str, &endptr, 10);
        if (*endptr != '\0' || declared_size == 0 || blen != (size_t)declared_size) {
            say("[ERR] Kich thuoc file nhan duoc khong khop");
            return;
        }
        if (mkdir(DOWNLOAD_DIR, 0755) < 0 && errno != EEXIST) {
            say("[ERR] Khong tao duoc thu muc %s", DOWNLOAD_DIR);
            return;
        }
        snprintf(save_path, sizeof(save_path), "%s/%s_%s", DOWNLOAD_DIR, sender, filename);
        out_fp = fopen(save_path, "wb");
        if (!out_fp) {
            say("[ERR] Khong ghi duoc file %s", save_path);
            return;
        }
        if (fwrite(body, 1, blen, out_fp) != blen) {
            fclose(out_fp);
            say("[ERR] Loi ghi du lieu vao %s", save_path);
            return;
        }
        fclose(out_fp);
        say("[FILE] %s: %s (%zu bytes) -> %s", sender, filename, blen, save_path);
    } else {
        say("[ERR] Phan hoi khong xac dinh tu server");
    }
}

/* TODO 3: Luồng nhận (chạy nền suốt đời của chương trình).
 *   Lặp: recv_msg(g_fd, &plain, &plen)
 *     RECV_OK      -> handle_incoming(plain, plen); free(plain)
 *     RECV_BAD     -> say("[ERR] ...") rồi tiếp tục
 *     còn lại      -> say("[ERR] Mat ket noi toi server"); exit(1);
 *   Trả về NULL khi kết thúc (thực tế không tới được). */
void *recv_thread(void *arg)
{
    unsigned char *plain = NULL;
    size_t plen = 0;
    int recv_status;

    (void)arg;
    for (;;) {
        recv_status = recv_msg(g_fd, &plain, &plen);
        if (recv_status == RECV_OK) {
            handle_incoming(plain, plen);
            free(plain);
            plain = NULL;
        } else if (recv_status == RECV_BAD) {
            say("[ERR] Khong giai ma duoc frame tu server");
        } else {
            say("[ERR] Mat ket noi toi server");
            exit(1);
        }
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Xử lý lệnh nhập từ bàn phím                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Kiểm tra tên file có phần mở rộng thuộc danh sách ảnh cho phép hay không
 *        (png, jpg, jpeg, gif, bmp - không phân biệt hoa thường).
 *
 * @param[in] filename Tên file cần kiểm tra.
 * @return int 1 nếu hợp lệ, 0 nếu không hợp lệ.
 */
static int has_valid_image_ext(const char *filename)
{
    const char *dot = strrchr(filename, '.');
    const char *ext;

    if (!dot || dot == filename || dot[1] == '\0') {
        return 0;
    }
    ext = dot + 1;
    return strcasecmp(ext, "png") == 0 ||
           strcasecmp(ext, "jpg") == 0 ||
           strcasecmp(ext, "jpeg") == 0 ||
           strcasecmp(ext, "gif") == 0 ||
           strcasecmp(ext, "bmp") == 0;
}

/* TODO 4: Xử lý một dòng lệnh đã bỏ '\n'. Trả 1 nếu cần thoát chương trình.
 *   Các lệnh (đề bài mục 5.2):
 *     /register <user> <pass>  -> gửi "REGISTER <user> <pass>"
 *     /login <user> <pass>     -> gửi "LOGIN <user> <pass>"
 *     /list                    -> gửi "LIST"
 *     /msg <user> <nội dung>   -> gửi "MSG <user> <nội dung>" (nội dung 1..1024 byte)
 *     /file <user> <đường_dẫn> -> đọc file ảnh và gửi "FILE <user> <tên> <size>" + dữ liệu
 *     /quit                    -> trả 1
 *   Kiểm tra cục bộ và báo "[ERR] ..." (không gửi gì) khi:
 *     - sai cú pháp (thiếu/thừa tham số, lệnh không bắt đầu bằng '/' hoặc không có trong danh sách)
 *     - /file: đuôi không thuộc png/jpg/jpeg/gif/bmp (không phân biệt hoa thường),
 *              không mở được file, file rỗng, file > 10 MiB, tên file > 128 byte
 *     - /msg: nội dung rỗng hoặc > 1024 byte
 *   Nếu send_cmd() lỗi: say("[ERR] Mat ket noi toi server") và trả 1. */
int handle_command(char *line)
{
    char *cursor = line;
    char cmd[32];
    char hdr[MAX_HEADER_LEN + 1];

    if (line[0] != '/') {
        say("[ERR] Lenh phai bat dau bang '/'");
        return 0;
    }
    if (take_token(&cursor, cmd, sizeof(cmd)) != 1) {
        say("[ERR] Lenh khong hop le");
        return 0;
    }

    if (strcmp(cmd, "/register") == 0 || strcmp(cmd, "/login") == 0) {
        char username[256];
        char password[256];
        const char *proto_cmd = (strcmp(cmd, "/register") == 0) ? "REGISTER" : "LOGIN";

        if (take_token(&cursor, username, sizeof(username)) != 1 ||
            take_token(&cursor, password, sizeof(password)) != 1 ||
            !at_end(cursor)) {
            say("[ERR] Cu phap: %s <user> <pass>", cmd);
            return 0;
        }
        snprintf(hdr, sizeof(hdr), "%s %s %s", proto_cmd, username, password);
        if (send_cmd(hdr, NULL, 0) != 0) {
            say("[ERR] Mat ket noi toi server");
            return 1;
        }
    } else if (strcmp(cmd, "/list") == 0) {
        if (!at_end(cursor)) {
            say("[ERR] Cu phap: /list");
            return 0;
        }
        if (send_cmd("LIST", NULL, 0) != 0) {
            say("[ERR] Mat ket noi toi server");
            return 1;
        }
    } else if (strcmp(cmd, "/msg") == 0) {
        char recipient[256];
        size_t text_len;

        if (take_token(&cursor, recipient, sizeof(recipient)) != 1 || *cursor != ' ') {
            say("[ERR] Cu phap: /msg <user> <noi dung>");
            return 0;
        }
        cursor++; /* Bỏ qua đúng 1 dấu cách sau <user> */
        text_len = strlen(cursor);
        if (text_len == 0 || text_len > MAX_TEXT_LEN) {
            say("[ERR] Noi dung tin nhan phai tu 1 den 1024 byte");
            return 0;
        }
        snprintf(hdr, sizeof(hdr), "MSG %s %s", recipient, cursor);
        if (send_cmd(hdr, NULL, 0) != 0) {
            say("[ERR] Mat ket noi toi server");
            return 1;
        }
    } else if (strcmp(cmd, "/file") == 0) {
        char recipient[256];
        char filepath[1024];
        const char *filename;
        const char *slash_fwd;
        const char *slash_bwd;
        size_t fname_len;
        FILE *file_fp;
        long file_size;
        unsigned char *file_buf;
        int send_rc;

        if (take_token(&cursor, recipient, sizeof(recipient)) != 1 ||
            take_token(&cursor, filepath, sizeof(filepath)) != 1 ||
            !at_end(cursor)) {
            say("[ERR] Cu phap: /file <user> <duong_dan>");
            return 0;
        }

        slash_fwd = strrchr(filepath, '/');
        slash_bwd = strrchr(filepath, '\\');
        filename = filepath;
        if (slash_fwd && (!slash_bwd || slash_fwd > slash_bwd)) {
            filename = slash_fwd + 1;
        } else if (slash_bwd) {
            filename = slash_bwd + 1;
        }

        fname_len = strlen(filename);
        if (fname_len == 0 || fname_len > MAX_FNAME_LEN) {
            say("[ERR] Ten file khong hop le hoac dai qua 128 byte");
            return 0;
        }
        if (!has_valid_image_ext(filename)) {
            say("[ERR] Chi chap nhan file anh (.png, .jpg, .jpeg, .gif, .bmp)");
            return 0;
        }

        file_fp = fopen(filepath, "rb");
        if (!file_fp) {
            say("[ERR] Khong mo duoc file: %s", filepath);
            return 0;
        }
        if (fseek(file_fp, 0, SEEK_END) != 0 ||
            (file_size = ftell(file_fp)) < 0 ||
            fseek(file_fp, 0, SEEK_SET) != 0) {
            fclose(file_fp);
            say("[ERR] Khong doc duoc kich thuoc file");
            return 0;
        }
        if (file_size == 0 || (unsigned long)file_size > MAX_FILE_SIZE) {
            fclose(file_fp);
            say("[ERR] File rong hoac vuot qua 10 MiB");
            return 0;
        }

        file_buf = malloc((size_t)file_size);
        if (!file_buf) {
            fclose(file_fp);
            say("[ERR] Khong du bo nho doc file");
            return 0;
        }
        if (fread(file_buf, 1, (size_t)file_size, file_fp) != (size_t)file_size) {
            free(file_buf);
            fclose(file_fp);
            say("[ERR] Loi doc du lieu file");
            return 0;
        }
        fclose(file_fp);

        snprintf(hdr, sizeof(hdr), "FILE %s %s %ld", recipient, filename, file_size);
        send_rc = send_cmd(hdr, file_buf, (size_t)file_size);
        free(file_buf);
        if (send_rc != 0) {
            say("[ERR] Mat ket noi toi server");
            return 1;
        }
    } else if (strcmp(cmd, "/quit") == 0) {
        if (!at_end(cursor)) {
            say("[ERR] Cu phap: /quit");
            return 0;
        }
        return 1;
    } else {
        say("[ERR] Lenh khong ton tai: %s", cmd);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* main (ĐÃ CUNG CẤP)                                                   */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    struct sockaddr_in addr;
    pthread_t tid;
    char line[4096];
    long port;
    char *end;

    if (argc != 3) {
        fprintf(stderr, "Usage: %s IPAddress PortNumber\n", argv[0]);
        return 1;
    }
    port = strtol(argv[2], &end, 10);
    if (*end != '\0' || port < 1 || port > 65535) {
        say("[ERR] Cong khong hop le: %s", argv[2]);
        return 1;
    }

    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, argv[1], &addr.sin_addr) != 1) {
        say("[ERR] Dia chi IPv4 khong hop le: %s", argv[1]);
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);
    g_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (g_fd < 0 || connect(g_fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        say("[ERR] Khong ket noi duoc toi %s:%s", argv[1], argv[2]);
        return 1;
    }
    say("[INFO] Da ket noi toi %s:%s", argv[1], argv[2]);

    pthread_create(&tid, NULL, recv_thread, NULL);
    pthread_detach(tid);

    while (fgets(line, sizeof line, stdin)) {
        size_t n = strlen(line);

        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = '\0';
        if (n == 0)
            continue;
        if (handle_command(line))
            break;
    }
    return 0;
}
