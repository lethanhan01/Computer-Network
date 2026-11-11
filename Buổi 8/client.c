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
    (void)hdr; (void)body; (void)blen;
    return -1;
}

/* ------------------------------------------------------------------ */
/* Nhận và hiển thị frame từ server                                     */
/* ------------------------------------------------------------------ */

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
    (void)plain; (void)plen;
}

/* TODO 3: Luồng nhận (chạy nền suốt đời của chương trình).
 *   Lặp: recv_msg(g_fd, &plain, &plen)
 *     RECV_OK      -> handle_incoming(plain, plen); free(plain)
 *     RECV_BAD     -> say("[ERR] ...") rồi tiếp tục
 *     còn lại      -> say("[ERR] Mat ket noi toi server"); exit(1);
 *   Trả về NULL khi kết thúc (thực tế không tới được). */
void *recv_thread(void *arg)
{
    (void)arg;
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Xử lý lệnh nhập từ bàn phím                                          */
/* ------------------------------------------------------------------ */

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
    (void)line;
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
