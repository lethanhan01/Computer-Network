/*
 * server.c - Server chat TCP đa luồng (BÀI LÀM CỦA SINH VIÊN)
 *
 * Cú pháp: ./server PortNumber
 *
 * Đã cung cấp sẵn: cấu trúc dữ liệu, tách token, kiểm tra hợp lệ, gửi
 * trả lời (reply_ok/reply_err), bộ phân phối lệnh handle_plain(), main().
 *
 * SINH VIÊN PHẢI HOÀN THIỆN các hàm đánh dấu TODO. Xem đề bài, mục 3 và 4.
 * Mọi truy cập danh sách online và account.txt phải nằm trong g_lock.
 * Mọi lần ghi lên socket phải nằm trong c->wlock (xem send_to).
 */
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "common.h"

#define MAX_ONLINE 64

typedef struct conn {
    int fd;
    pthread_mutex_t wlock;          /* khóa ghi socket */
    char user[MAX_USER_LEN + 1];    /* rỗng nếu chưa đăng nhập */
} conn_t;

pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
conn_t *g_online[MAX_ONLINE];        /* NULL = ô trống; bảo vệ bởi g_lock */

/* ------------------------------------------------------------------ */
/* Tiện ích (ĐÃ CUNG CẤP)                                               */
/* ------------------------------------------------------------------ */

int valid_user(const char *s)
{
    size_t n = strlen(s), i;

    if (n < MIN_USER_LEN || n > MAX_USER_LEN)
        return 0;
    for (i = 0; i < n; i++)
        if (!(isalnum((unsigned char)s[i]) || s[i] == '_'))
            return 0;
    return 1;
}

int valid_pass(const char *s)
{
    size_t n = strlen(s);
    return n >= MIN_PASS_LEN && n <= MAX_PASS_LEN;
}

int valid_fname(const char *s)
{
    size_t n = strlen(s);
    if (n == 0 || n > MAX_FNAME_LEN)
        return 0;
    return strchr(s, '/') == NULL && strchr(s, '\\') == NULL;
}

/* Lấy token tiếp theo (phân cách bởi khoảng trắng).
 * Trả 1 nếu có token, 0 nếu hết chuỗi, -1 nếu token dài hơn cap-1. */
static int take_token(char **s, char *out, size_t cap)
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

/* Trả 1 nếu chỉ còn khoảng trắng (hoặc hết chuỗi). */
int at_end(char *s)
{
    while (*s == ' ')
        s++;
    return *s == '\0';
}

/* ------------------------------------------------------------------ */
/* Gửi dữ liệu                                                          */
/* ------------------------------------------------------------------ */

/* TODO 1: Gửi một frame (header, body) lên socket của c.
 *   - Phải khóa c->wlock trước khi gọi send_msg() và mở khóa sau đó.
 *   - Trả về giá trị của send_msg(): 0 nếu thành công, -1 nếu lỗi.
 *   Lý do: nhiều luồng có thể cùng ghi lên một socket (chuyển tiếp MSG/FILE
 *   từ người khác). Nếu không khóa, frame sẽ bị xen kẽ và hỏng. */
int send_to(conn_t *c, const char *hdr, const void *body, size_t blen)
{
    int send_result;

    pthread_mutex_lock(&c->wlock);
    send_result = send_msg(c->fd, hdr, body, blen);
    pthread_mutex_unlock(&c->wlock);
    return send_result;
}

static void reply_ok(conn_t *c, const char *text)
{
    char hdr[MAX_HEADER_LEN + 1];

    snprintf(hdr, sizeof hdr, "OK %s", text);
    send_to(c, hdr, NULL, 0);
}

static void reply_err(conn_t *c, int code, const char *text)
{
    char hdr[MAX_HEADER_LEN + 1];

    snprintf(hdr, sizeof hdr, "ERR %d %s", code, text);
    send_to(c, hdr, NULL, 0);
}

/* ------------------------------------------------------------------ */
/* File account.txt và danh sách online (gọi khi ĐANG giữ g_lock)       */
/* ------------------------------------------------------------------ */

/* TODO 2: Tìm user trong ACCOUNT_FILE ("account.txt").
 *   Mỗi dòng có dạng "<username> <sha256_hex>".
 *   Trả 1 nếu tìm thấy và ghi hash vào hash_out[65]; trả 0 nếu không có
 *   (kể cả khi file chưa tồn tại). Dùng sha256_hex() ở crypto.c để băm. */
int account_find(const char *user, char hash_out[65])
{
    FILE *account_fp = fopen(ACCOUNT_FILE, "r");
    char file_user[MAX_USER_LEN + 1];
    char file_hash[65];

    if (!account_fp) {
        return 0;
    }
    while (fscanf(account_fp, "%20s %64s", file_user, file_hash) == 2) {
        if (strcmp(file_user, user) == 0) {
            memcpy(hash_out, file_hash, 65);
            fclose(account_fp);
            return 1;
        }
    }
    fclose(account_fp);
    return 0;
}

/* TODO 3: Ghi thêm một dòng "<user> <hash>" vào cuối ACCOUNT_FILE.
 *   Trả 0 nếu thành công, -1 nếu lỗi. */
int account_add(const char *user, const char hash[65])
{
    FILE *account_fp = fopen(ACCOUNT_FILE, "a");

    if (!account_fp) {
        return -1;
    }
    if (fprintf(account_fp, "%s %s\n", user, hash) < 0 || fflush(account_fp) != 0) {
        fclose(account_fp);
        return -1;
    }
    fclose(account_fp);
    return 0;
}

/* TODO 4: Tìm kết nối đang đăng nhập với username `user` trong g_online.
 *   Trả con trỏ conn_t* hoặc NULL. */
conn_t *online_find(const char *user)
{
    int i;

    for (i = 0; i < MAX_ONLINE; i++) {
        if (g_online[i] != NULL && strcmp(g_online[i]->user, user) == 0) {
            return g_online[i];
        }
    }
    return NULL;
}

/* TODO 5: Thêm c vào g_online (vào ô NULL đầu tiên). Trả 0 nếu OK, -1 nếu đầy. */
int online_add(conn_t *c)
{
    int i;

    for (i = 0; i < MAX_ONLINE; i++) {
        if (g_online[i] == NULL) {
            g_online[i] = c;
            return 0;
        }
    }
    return -1;
}

/* TODO 6: Gỡ c khỏi g_online (nếu có). Không làm gì nếu c không có trong bảng. */
void online_remove(conn_t *c)
{
    int i;

    for (i = 0; i < MAX_ONLINE; i++) {
        if (g_online[i] == c) {
            g_online[i] = NULL;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Xử lý từng lệnh                                                      */
/* ------------------------------------------------------------------ */

/* TODO 7: REGISTER <user> <pass>   (đề bài mục 3.2, 4)
 *   - Nếu c đã đăng nhập: ERR 403.
 *   - Kiểm tra cú pháp: đúng 2 tham số, !at_end sau đó, valid_user, valid_pass.
 *     Sai: ERR 400 (dùng take_token/at_end/valid_user/valid_pass như handle_plain).
 *   - Băm mật khẩu bằng sha256_hex(); khóa g_lock; nếu user đã có: ERR 409;
 *     nếu không: account_add() rồi OK. Mở khóa g_lock trước khi reply_*. */
void cmd_register(conn_t *c, char *p)
{
    char username[MAX_USER_LEN + 1];
    char password[MAX_PASS_LEN + 1];
    char pass_hash[65];
    char existing_hash[65];
    int add_rc;

    if (c->user[0] != '\0') {
        reply_err(c, ERR_FORBIDDEN, "Ket noi da dang nhap");
        return;
    }
    if (take_token(&p, username, sizeof(username)) != 1 ||
        take_token(&p, password, sizeof(password)) != 1 ||
        !at_end(p) || !valid_user(username) || !valid_pass(password)) {
        reply_err(c, ERR_BAD_REQUEST, "Sai cu phap hoac tham so REGISTER");
        return;
    }
    if (sha256_hex((const unsigned char *)password, strlen(password), pass_hash) != 0) {
        reply_err(c, ERR_INTERNAL, "Loi bam mat khau");
        return;
    }

    pthread_mutex_lock(&g_lock);
    if (account_find(username, existing_hash)) {
        pthread_mutex_unlock(&g_lock);
        reply_err(c, ERR_CONFLICT, "Tai khoan da ton tai");
        return;
    }
    add_rc = account_add(username, pass_hash);
    pthread_mutex_unlock(&g_lock);

    if (add_rc != 0) {
        reply_err(c, ERR_INTERNAL, "Khong ghi duoc file tai khoan");
        return;
    }
    reply_ok(c, "REGISTERED");
}

/* TODO 8: LOGIN <user> <pass>   (đề bài mục 3.2, 4)
 *   - Nếu c đã đăng nhập: ERR 403.
 *   - Sai cú pháp: ERR 400.
 *   - Khóa g_lock. Không có user hoặc sai hash: ERR 401.
 *   - Nếu user đang online ở kết nối khác (online_find != NULL): ERR 409.
 *   - Nếu được: gán c->user rồi online_add(c); OK. Đảm bảo gán c->user
 *     xảy ra TRONG g_lock để luồng khác đọc đúng. */
void cmd_login(conn_t *c, char *p)
{
    char username[MAX_USER_LEN + 1];
    char password[MAX_PASS_LEN + 1];
    char pass_hash[65];
    char stored_hash[65];

    if (c->user[0] != '\0') {
        reply_err(c, ERR_FORBIDDEN, "Ket noi da dang nhap");
        return;
    }
    if (take_token(&p, username, sizeof(username)) != 1 ||
        take_token(&p, password, sizeof(password)) != 1 ||
        !at_end(p) || !valid_user(username) || !valid_pass(password)) {
        reply_err(c, ERR_BAD_REQUEST, "Sai cu phap hoac tham so LOGIN");
        return;
    }
    if (sha256_hex((const unsigned char *)password, strlen(password), pass_hash) != 0) {
        reply_err(c, ERR_INTERNAL, "Loi bam mat khau");
        return;
    }

    pthread_mutex_lock(&g_lock);
    if (!account_find(username, stored_hash) || strcmp(pass_hash, stored_hash) != 0) {
        pthread_mutex_unlock(&g_lock);
        reply_err(c, ERR_BAD_CRED, "Sai tai khoan hoac mat khau");
        return;
    }
    if (online_find(username) != NULL) {
        pthread_mutex_unlock(&g_lock);
        reply_err(c, ERR_CONFLICT, "Tai khoan dang online o ket noi khac");
        return;
    }
    snprintf(c->user, sizeof(c->user), "%s", username);
    if (online_add(c) != 0) {
        c->user[0] = '\0';
        pthread_mutex_unlock(&g_lock);
        reply_err(c, ERR_INTERNAL, "Danh sach online da day");
        return;
    }
    pthread_mutex_unlock(&g_lock);

    reply_ok(c, "LOGGED IN");
}

/* TODO 9: LIST   (đề bài mục 3.2)
 *   - Chưa đăng nhập: ERR 403.
 *   - Trả "OK USERS <u1> <u2> ..." gồm mọi user đang online (kể cả mình).
 *   - Đọc g_online trong g_lock, dựng chuỗi trong buffer, rồi reply_ok. */
void cmd_list(conn_t *c)
{
    char list_buf[MAX_HEADER_LEN];
    size_t offset = 0;
    int i;

    if (c->user[0] == '\0') {
        reply_err(c, ERR_FORBIDDEN, "Chua dang nhap");
        return;
    }

    offset += (size_t)snprintf(list_buf, sizeof(list_buf), "USERS");
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < MAX_ONLINE; i++) {
        if (g_online[i] != NULL && g_online[i]->user[0] != '\0' &&
            offset < sizeof(list_buf) - 1) {
            offset += (size_t)snprintf(list_buf + offset, sizeof(list_buf) - offset,
                                       " %s", g_online[i]->user);
        }
    }
    pthread_mutex_unlock(&g_lock);

    reply_ok(c, list_buf);
}

/* TODO 10: MSG <user> <nội dung>   (đề bài mục 3.2, 4)
 *   - Chưa đăng nhập: ERR 403. Sai cú pháp / user sai định dạng: ERR 400.
 *   - Nội dung là phần còn lại của dòng (có khoảng trắng), 1..1024 byte.
 *     Rỗng hoặc quá dài: ERR 400.
 *   - Khóa g_lock; tìm người nhận; không online: ERR 404.
 *   - Gửi cho người nhận frame "MSG <người_gửi> <nội dung>" (send_to),
 *     rồi trả "OK SENT" cho người gửi. Lỗi gửi: ERR 500. */
void cmd_msg(conn_t *c, char *p)
{
    char recipient[MAX_USER_LEN + 1];
    char relay_hdr[MAX_HEADER_LEN + 1];
    size_t text_len;
    conn_t *target_conn;
    int send_rc;

    if (c->user[0] == '\0') {
        reply_err(c, ERR_FORBIDDEN, "Chua dang nhap");
        return;
    }
    if (take_token(&p, recipient, sizeof(recipient)) != 1 || !valid_user(recipient)) {
        reply_err(c, ERR_BAD_REQUEST, "Nguoi nhan khong hop le");
        return;
    }
    if (*p != ' ') {
        reply_err(c, ERR_BAD_REQUEST, "Thieu noi dung tin nhan");
        return;
    }
    p++; /* Bỏ qua đúng 1 dấu cách phân cách sau <user_nhận> */
    text_len = strlen(p);
    if (text_len == 0 || text_len > MAX_TEXT_LEN) {
        reply_err(c, ERR_BAD_REQUEST, "Do dai tin nhan khong hop le");
        return;
    }

    snprintf(relay_hdr, sizeof(relay_hdr), "MSG %s %s", c->user, p);

    /* Giữ g_lock khi gọi send_to (thứ tự khóa: g_lock -> target_conn->wlock)
     * để chống use-after-free nếu target_conn ngắt kết nối đột ngột */
    pthread_mutex_lock(&g_lock);
    target_conn = online_find(recipient);
    if (!target_conn) {
        pthread_mutex_unlock(&g_lock);
        reply_err(c, ERR_NOT_FOUND, "Nguoi nhan khong online");
        return;
    }
    send_rc = send_to(target_conn, relay_hdr, NULL, 0);
    pthread_mutex_unlock(&g_lock);

    if (send_rc != 0) {
        reply_err(c, ERR_INTERNAL, "Khong gui duoc tin nhan");
        return;
    }
    reply_ok(c, "SENT");
}

/* TODO 11: FILE <user> <tên_file> <size>\n<dữ liệu>   (đề bài mục 3.2, 4)
 *   - Chưa đăng nhập: ERR 403.
 *   - Sai cú pháp; tên file sai (valid_fname); size không phải số hoặc = 0: ERR 400.
 *   - size > MAX_FILE_SIZE: ERR 413.
 *   - blen (độ dài phần thân thực tế) phải bằng size, nếu không: ERR 400.
 *   - Không online: ERR 404. Nếu được: gửi cho người nhận
 *     "FILE <người_gửi> <tên_file> <size>" + body; rồi OK SENT.
 *   Lưu ý: dữ liệu phần thân đã được đọc đầy đủ trước khi vào hàm này. */
void cmd_file(conn_t *c, char *p, const unsigned char *body, size_t blen)
{
    char recipient[MAX_USER_LEN + 1];
    char filename[MAX_FNAME_LEN + 1];
    char size_str[32];
    char relay_hdr[MAX_HEADER_LEN + 1];
    char *endptr = NULL;
    unsigned long long declared_size;
    size_t i;
    conn_t *target_conn;
    int send_rc;

    if (c->user[0] == '\0') {
        reply_err(c, ERR_FORBIDDEN, "Chua dang nhap");
        return;
    }
    if (take_token(&p, recipient, sizeof(recipient)) != 1 ||
        take_token(&p, filename, sizeof(filename)) != 1 ||
        take_token(&p, size_str, sizeof(size_str)) != 1 ||
        !at_end(p) || !valid_user(recipient) || !valid_fname(filename)) {
        reply_err(c, ERR_BAD_REQUEST, "Sai cu phap hoac tham so FILE");
        return;
    }
    for (i = 0; size_str[i] != '\0'; i++) {
        if (!isdigit((unsigned char)size_str[i])) {
            reply_err(c, ERR_BAD_REQUEST, "Kich thuoc file phai la so nguyen duong");
            return;
        }
    }
    errno = 0;
    declared_size = strtoull(size_str, &endptr, 10);
    if (errno != 0 || *endptr != '\0' || declared_size == 0) {
        reply_err(c, ERR_BAD_REQUEST, "Kich thuoc file khong hop le");
        return;
    }
    if (declared_size > MAX_FILE_SIZE) {
        reply_err(c, ERR_TOO_LARGE, "Kich thuoc file vuot qua 10 MiB");
        return;
    }
    if (blen != (size_t)declared_size) {
        reply_err(c, ERR_BAD_REQUEST, "So byte du lieu khong khop size");
        return;
    }

    snprintf(relay_hdr, sizeof(relay_hdr), "FILE %s %s %zu", c->user, filename, blen);

    pthread_mutex_lock(&g_lock);
    target_conn = online_find(recipient);
    if (!target_conn) {
        pthread_mutex_unlock(&g_lock);
        reply_err(c, ERR_NOT_FOUND, "Nguoi nhan khong online");
        return;
    }
    send_rc = send_to(target_conn, relay_hdr, body, blen);
    pthread_mutex_unlock(&g_lock);

    if (send_rc != 0) {
        reply_err(c, ERR_INTERNAL, "Khong chuyen tiep duoc file");
        return;
    }
    reply_ok(c, "SENT");
}

/* Xử lý một frame đã giải mã (ĐÃ CUNG CẤP). Trả 1 nếu cần đóng kết nối. */
int handle_plain(conn_t *c, unsigned char *plain, size_t plen)
{
    char header[MAX_HEADER_LEN + 1], cmd[16];
    const unsigned char *body = NULL;
    size_t blen = 0;
    char *p;

    if (split_msg(plain, plen, header, sizeof header, &body, &blen) != 0) {
        reply_err(c, ERR_BAD_REQUEST, "Thieu xuong dong hoac dong lenh qua dai");
        return 0;
    }
    p = header;
    if (take_token(&p, cmd, sizeof cmd) != 1) {
        reply_err(c, ERR_BAD_REQUEST, "Lenh rong");
        return 0;
    }

    if (strcmp(cmd, "REGISTER") == 0)
        cmd_register(c, p);
    else if (strcmp(cmd, "LOGIN") == 0)
        cmd_login(c, p);
    else if (strcmp(cmd, "LIST") == 0)
        cmd_list(c);
    else if (strcmp(cmd, "MSG") == 0)
        cmd_msg(c, p);
    else if (strcmp(cmd, "FILE") == 0)
        cmd_file(c, p, body, blen);
    else if (strcmp(cmd, "QUIT") == 0) {
        reply_ok(c, "BYE");
        return 1;
    } else
        reply_err(c, ERR_BAD_REQUEST, "Lenh khong hop le");
    return 0;
}

/* ------------------------------------------------------------------ */
/* Luồng phục vụ một kết nối                                            */
/* ------------------------------------------------------------------ */

/* TODO 12: Vòng lặp phục vụ một kết nối (chạy trong pthread riêng).
 *   - Lặp: recv_msg() rồi:
 *       RECV_IO       -> thoát vòng lặp (client đóng/lỗi mạng)
 *       RECV_TOO_BIG  -> reply_err(413), thoát vòng lặp
 *       RECV_BAD      -> reply_err(400), tiếp tục
 *       RECV_OK       -> handle_plain(); free(plain); nếu trả 1 thì thoát
 *   - Khi thoát: gỡ c khỏi g_online (khóa g_lock), đóng socket,
 *     destroy wlock, free(c). Server KHÔNG được dừng vì một client lỗi. */
void *conn_thread(void *arg)
{
    conn_t *c = arg;
    unsigned char *plain = NULL;
    size_t plen = 0;
    int recv_status;
    int should_close;

    for (;;) {
        recv_status = recv_msg(c->fd, &plain, &plen);
        if (recv_status == RECV_IO) {
            break;
        }
        if (recv_status == RECV_TOO_BIG) {
            reply_err(c, ERR_TOO_LARGE, "Frame vuot qua 12 MiB");
            break;
        }
        if (recv_status == RECV_BAD) {
            reply_err(c, ERR_BAD_REQUEST, "Khong giai ma duoc frame");
            continue;
        }
        should_close = handle_plain(c, plain, plen);
        free(plain);
        plain = NULL;
        if (should_close) {
            break;
        }
    }

    pthread_mutex_lock(&g_lock);
    online_remove(c);
    pthread_mutex_unlock(&g_lock);

    close(c->fd);
    pthread_mutex_destroy(&c->wlock);
    free(c);
    return NULL;
}

/* ------------------------------------------------------------------ */
/* main (ĐÃ CUNG CẤP)                                                   */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    int lfd, opt = 1, port;
    long v;
    char *end;
    struct sockaddr_in addr;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s PortNumber\n", argv[0]);
        return 1;
    }
    v = strtol(argv[1], &end, 10);
    if (*end != '\0' || v < 1 || v > 65535) {
        fprintf(stderr, "Cong khong hop le: %s\n", argv[1]);
        return 1;
    }
    port = (int)v;

    signal(SIGPIPE, SIG_IGN);

    lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) {
        perror("socket");
        return 1;
    }
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);

    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        perror("bind");
        return 1;
    }
    if (listen(lfd, 16) < 0) {
        perror("listen");
        return 1;
    }
    printf("Server dang lang nghe tren cong %d\n", port);
    fflush(stdout);

    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        conn_t *c;
        pthread_t tid;
        pthread_attr_t attr;

        if (cfd < 0) {
            if (errno != EINTR)
                perror("accept");
            continue;
        }
        c = calloc(1, sizeof *c);
        if (!c) {
            close(cfd);
            continue;
        }
        c->fd = cfd;
        pthread_mutex_init(&c->wlock, NULL);

        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        if (pthread_create(&tid, &attr, conn_thread, c) != 0) {
            perror("pthread_create");
            pthread_mutex_destroy(&c->wlock);
            close(cfd);
            free(c);
        }
        pthread_attr_destroy(&attr);
    }
    return 0;
}
