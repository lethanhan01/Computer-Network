# Coding Conventions - IT4062: Lập Trình Mạng

Tài liệu tra cứu đầy đủ (giải thích lý do, ví dụ đúng/sai, Doxygen và mẫu `Makefile`) áp dụng cho toàn bộ bài tập thực hành môn Lập Trình Mạng (IT4062). Checklist ngắn gọn bắt buộc cho AI/review xem tại [.agents/rules/c-best-practices.md](.agents/rules/c-best-practices.md).

Các mục dưới đây đánh số khớp 1-1 với mã quy chuẩn `R1`–`R5`.

---

## Mục lục

1. [R1. Đơn giản hóa luồng điều khiển](#r1-đơn-giản-hóa-luồng-điều-khiển)
2. [R2. Cú pháp C tường minh](#r2-cú-pháp-c-tường-minh)
3. [R3. An toàn bộ nhớ, chuỗi, kiểu dữ liệu & Biên tin cậy](#r3-an-toàn-bộ-nhớ-chuỗi-kiểu-dữ-liệu--biên-tin-cậy)
4. [R4. Lập trình Mạng POSIX](#r4-lập-trình-mạng-posix)
5. [R5. Định dạng, đặt tên, chú thích, Doxygen & Makefile](#r5-định-dạng-đặt-tên-chú-thích-doxygen--makefile)

---

## R1. Đơn giản hóa luồng điều khiển

Mục tiêu là giữ mã C ngắn gọn, phẳng, đọc một lượt là nắm được luồng xử lý chính mà không phải lần theo nhiều tầng `if` lồng nhau hay biến cờ phụ.

- **`R1.1` `switch`/`case` cho nhánh rời rạc:** áp dụng khi rẽ nhánh từ **3 giá trị rời rạc trở lên** (`enum`, `int`, `char`). Luôn có `break;` (hoặc `return;`), chỉ fall-through khi ghi `/* fallthrough */`, và luôn có `default:` để xử lý giá trị ngoài dự kiến.
- **`R1.2` Bảng tra cứu `static const`:** khi có **4 cặp ánh xạ cố định trở lên** (mã lỗi -> thông báo, tên lệnh -> enum/handler), gom vào mảng `static const` dùng designated initializer thay cho chuỗi `if`/`else if`.
- **`R1.3` Guard clause & thân hàm phẳng:** kiểm tra điều kiện lỗi/biên sớm rồi `return`/`continue`/`break` để giữ độ lồng tối đa **3 tầng**. Không viết `else` ngay sau lệnh nhảy thoát, tránh phủ định kép.
- **`R1.4` Tránh biến cờ rườm rà:** trả về hoặc `break` trực tiếp tại nhánh tìm thấy; dùng 1 `enum` trạng thái thay cho nhiều cờ `int` loại trừ nhau.
- **`R1.5` YAGNI & tách hàm hợp lý:** mốc **~50–60 dòng** là ngưỡng định hướng để cân nhắc tách hàm theo trách nhiệm đơn (không cắt vụn một hàm mạch lạc, cũng không viết wrapper 2–3 dòng vô nghĩa).
- **`R1.6` Dọn tài nguyên không dùng `goto`:** với 1–2 tài nguyên cục bộ, đóng trực tiếp trước mỗi `return` sớm; với từ 3 tài nguyên trở lên, gom vào `struct` ngữ cảnh cục bộ kèm 1 hàm `destroy_xxx()` hoặc tách hàm con nhận tài nguyên đã mở.

```c
/* Nen dung: switch/case cho FSM + bang tra cuu static const */
typedef enum {
    STATE_HEADER = 0,
    STATE_BODY,
    STATE_CLOSING
} ConnState;

switch (client->state) {
    case STATE_HEADER:
        keep_going = process_header(client);
        break;
    case STATE_BODY:
        keep_going = process_body(client);
        break;
    case STATE_CLOSING:
        keep_going = flush_output(client);
        break;
    default:
        close_client(client);
        return;
}

typedef struct {
    int code;
    const char *message;
} ErrorEntry;

static const ErrorEntry ERROR_TABLE[] = {
    { .code = ERR_SYNTAX,  .message = "Error: Invalid syntax" },
    { .code = ERR_AUTH,    .message = "Error: Unauthorized" },
    { .code = ERR_TOOLONG, .message = "Error: Payload too large" },
    { .code = ERR_IO,      .message = "Error: Storage I/O failed" }
};

/* Nen dung: gom tai nguyen cuc bo vao struct + 1 ham destroy duy nhat */
typedef struct {
    FILE *src_fp;
    FILE *dst_fp;
    char *buf;
} CopyCtx;

static void destroy_copy_ctx(CopyCtx *ctx) {
    if (ctx->src_fp != NULL) {
        fclose(ctx->src_fp);
        ctx->src_fp = NULL;
    }
    if (ctx->dst_fp != NULL) {
        fclose(ctx->dst_fp);
        ctx->dst_fp = NULL;
    }
    free(ctx->buf);
    ctx->buf = NULL;
}

static int copy_file(const char *src_path, const char *dst_path) {
    CopyCtx ctx = {0};

    ctx.src_fp = fopen(src_path, "rb");
    if (ctx.src_fp == NULL) {
        perror("fopen");
        return -1;
    }
    ctx.dst_fp = fopen(dst_path, "wb");
    if (ctx.dst_fp == NULL) {
        perror("fopen");
        destroy_copy_ctx(&ctx);
        return -1;
    }
    ctx.buf = malloc(BUFFER_SIZE);
    if (ctx.buf == NULL) {
        perror("malloc");
        destroy_copy_ctx(&ctx);
        return -1;
    }

    int rc = copy_stream(ctx.src_fp, ctx.dst_fp, ctx.buf, BUFFER_SIZE);
    destroy_copy_ctx(&ctx);
    return rc;
}

/* Khong nen dung: long if nhieu tang chi de don tai nguyen o cuoi ham */
if (src_fp != NULL) {
    if (dst_fp != NULL) {
        if (buf != NULL) {
            rc = copy_stream(src_fp, dst_fp, buf, BUFFER_SIZE);
            free(buf);
        }
        fclose(dst_fp);
    }
    fclose(src_fp);
}
```

---

## R2. Cú pháp C tường minh

Cú pháp tường minh giúp tránh bug ẩn do thứ tự đánh giá biểu thức, short-circuit bỏ qua lời gọi cần thiết, hoặc nhầm dấu `=` với `==`.

- **`R2.1` Một lời gọi có side-effect mỗi dòng & báo lỗi đúng cơ chế:**
  - Tách riêng từng syscall, hàm I/O, hàm parse ra câu lệnh độc lập và kiểm tra ngay bên dưới.
  - Chỉ gộp điều kiện **thuần đọc** (ví dụ `if (buf == NULL || len == 0)`).
  - **Chọn đúng hàm in lỗi** (không gọi `perror()` máy móc cho mọi API):
    - Syscall POSIX & stdio đặt `errno` (`socket`, `bind`, `fopen`, `malloc`, ...): `perror("<ten_ham>")` hoặc `strerror(errno)`.
    - `pthread_*`: trả mã lỗi trực tiếp, **không đặt `errno`** -> `fprintf(stderr, "pthread_create: %s\n", strerror(rc))`.
    - `getaddrinfo()`: trả mã `EAI_*` -> `fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc))`.
    - `inet_pton()`: `1` hợp lệ, `0` sai định dạng chuỗi IP (không có `errno`), `-1` lỗi hệ thống (`perror`).
    - `fread()`: trả `0` ở cả EOF bình thường lẫn lỗi đọc -> kiểm tra `ferror(fp)` trước khi báo lỗi.
- **`R2.2` Điều kiện và chỉ số mảng thuần đọc:** tách `=`, `++`, `--` ra khỏi `if`/`while` và chỉ số mảng (`arr[idx] = val; idx++;`). Header vòng lặp `for (size_t i = 0; i < n; i++)` là ngoại lệ chuẩn.
- **`R2.3`–`R2.4` Rẽ nhánh & vòng lặp:** luôn dùng ngoặc nhọn `{}` cho `if`/`else`/`while`/`for`, cấm `?:` và `goto`, vòng lặp vô hạn viết thống nhất `while (1)`.
- **`R2.5` Khởi tạo `struct`:**
  - `struct` cục bộ và bảng hằng `static const`: dùng `{0}` hoặc designated initializer `{ .field = val }`.
  - Reset `struct` có sẵn hoặc khởi tạo `struct sockaddr_in`: dùng `memset(&addr, 0, sizeof(addr))` để đảm bảo xóa sạch các padding byte.
  - Cấm khởi tạo theo vị trí `{ a, b }` vì dễ sai khi thứ tự trường thay đổi.
- **`R2.6` Không cú pháp mẹo:** không dùng toán tử phẩy `,` để ghép lệnh; logic viết bằng hàm `static`, không viết macro nhiều lệnh.

```c
/* Nen dung: tach tung syscall, kiem tra dung co che loi, struct init ro rang */
int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
if (listen_fd < 0) {
    perror("socket");
    return -1;
}

int opt = 1;
if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
    perror("setsockopt");
    close(listen_fd);
    return -1;
}

struct sockaddr_in server_addr;
memset(&server_addr, 0, sizeof(server_addr));
server_addr.sin_family = AF_INET;
server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
server_addr.sin_port = htons(port);

if (bind(listen_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
    perror("bind");
    close(listen_fd);
    return -1;
}

struct timeval timeout_val = { .tv_sec = idle_sec, .tv_usec = 0 };

while (1) {
    size_t bytes_read = fread(chunk_buf, 1, sizeof(chunk_buf), file_ptr);
    if (bytes_read == 0) {
        if (ferror(file_ptr)) {
            fprintf(stderr, "Error: Failed to read file\n");
            return -1;
        }
        break;
    }
    if (send_all(client_fd, chunk_buf, bytes_read) < 0) {
        return -1;
    }
}

size_t write_len = remaining;
if (avail < remaining) {
    write_len = avail;
}

/* Khong nen dung: gop syscall, gan trong dieu kien, khoi tao vi tri, toan tu ?: */
if ((listen_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0 || bind(...) < 0) {
    perror("setup");
}
struct timeval timeout_val = { idle_sec, 0 };
for (;;) {
    while ((bytes_read = fread(chunk_buf, 1, sizeof(chunk_buf), file_ptr)) > 0) {
        buf[idx++] = is_safe ? ch : '_';
        if (--nready <= 0) {
            break;
        }
    }
}
```

---

## R3. An toàn bộ nhớ, chuỗi, kiểu dữ liệu & Biên tin cậy

Phần lớn lỗi crash và mất điểm tự chấm ở IT4062 đến từ tràn bộ đệm, cắt cụt chuỗi không kiểm tra, nhầm dấu `size_t`/`ssize_t`, hoặc tin tưởng dữ liệu từ socket.

- **`R3.1` Chuỗi & nhập liệu an toàn:**
  - Dùng `snprintf`, `fgets`, `memcpy`, `strnlen`, `strncmp`, `memcmp`.
  - Cấm `gets`, `strcpy`, `sprintf`, `strcat`, `scanf("%s")`, `sscanf("%s")` không giới hạn độ rộng.
  - Tránh `strncpy` vì không tự gắn `'\0'` khi nguồn dài hơn đích.
  - Với `fgets()`: kiểm tra nếu chuỗi không có `'\n'` và chưa `feof()` thì xả phần dư đến `'\n'` hoặc báo lỗi vượt độ dài.
- **`R3.2` Parse số & kiểm tra cắt cụt:**
  - Luôn gán `errno = 0` trước `strtol`/`strtoul`, kiểm tra `endptr` và khoảng hợp lệ; nếu giao thức không chấp nhận khoảng trắng đầu hoặc dấu `+`/`-`, kiểm tra `isdigit((unsigned char)str[0])` trước khi gọi.
  - Luôn kiểm tra `written < 0 || (size_t)written >= sizeof(buf)` sau `snprintf`.
- **`R3.3` Cấp phát động & chống tràn số:**
  - Kiểm tra `malloc`/`calloc != NULL`; nhận `realloc` qua con trỏ tạm để không mất con trỏ cũ khi hết RAM.
  - Đặt trần `MAX_*` trước khi nhân đôi bộ đệm (`new_cap = cap * 2`) hoặc cấp phát theo độ dài nhận từ mạng.
- **`R3.4` Giải phóng tài nguyên đối xứng:** mọi tài nguyên đã mở/cấp phát phải được giải phóng trên tất cả nhánh thoát và đặt lại `NULL` / `-1`.
- **`R3.5` Đúng kiểu & tránh UB:**
  - Dùng `size_t` cho kích thước/chỉ số; luôn kiểm tra `a >= b` trước `a - b` để tránh underflow.
  - Gán kết quả `recv`/`send`/`read`/`write` vào `ssize_t` trước khi kiểm tra `< 0`.
  - Dùng `socklen_t` cho độ dài địa chỉ socket, `uint16_t`/`uint32_t` cho trường mạng.
  - Ép `(unsigned char)` trước mọi hàm `<ctype.h>` (`isalnum`, `isdigit`, `toupper`, ...) để tránh UB khi `char` có dấu mang giá trị âm.
  - Khai báo `const` cho con trỏ chỉ đọc; hàm không tham số phải viết tường minh `(void)`.
- **`R3.6` Module `.h`/`.c` & an toàn biên tin cậy:**
  - File `.h` có include guard chuẩn (`#ifndef NAME_H`), chỉ `#include` header cần cho khai báo trong `.h`, chỉ chứa kiểu/hằng/prototype.
  - Hàm và biến nội bộ trong `.c` khai báo `static`; cờ dùng trong signal handler là `volatile sig_atomic_t`.
  - Dữ liệu từ mạng luôn là dữ liệu không tin cậy: chuẩn hóa tên file (lọc `../`, `/`, `\`, ký tự lạ) trước khi ghép đường dẫn ghi đĩa; không truyền chuỗi chưa kiểm soát vào `popen()`/`system()`.

```c
/* Nen dung: realloc qua con tro tam + tran kich thuoc + strtol + snprintf */
if (new_cap > MAX_INBUF_SIZE || new_cap < client->in_cap) {
    close_client(client);
    return;
}
char *grown = realloc(client->in_buf, new_cap);
if (grown == NULL) {
    close_client(client);
    return;
}
client->in_buf = grown;
client->in_cap = new_cap;

int written = snprintf(path_buf, sizeof(path_buf), "%s/%s", dir, safe_name);
if (written < 0 || (size_t)written >= sizeof(path_buf)) {
    fprintf(stderr, "Error: File path too long\n");
    return -1;
}

if (port_str == NULL || !isdigit((unsigned char)port_str[0])) {
    return 0;
}
errno = 0;
char *end_ptr = NULL;
long parsed_port = strtol(port_str, &end_ptr, 10);
if (errno != 0 || end_ptr == port_str || *end_ptr != '\0') {
    return 0;
}
if (parsed_port < MIN_PORT || parsed_port > MAX_PORT) {
    return 0;
}

/* Khong nen dung: mat con tro khi realloc loi, atoi, UB voi ctype */
client->in_buf = realloc(client->in_buf, new_cap);
sprintf(path_buf, "%s/%s", dir, raw_name);
int port = atoi(port_str);
if (isalnum(ch)) {
    return 1;
}
```

---

## R4. Lập trình Mạng POSIX

Trình tự thiết lập socket chuẩn:

- **TCP Server:** `socket()` -> `setsockopt(SO_REUSEADDR)` -> `bind()` -> `listen()` -> `accept()` -> `recv()` / `send()` -> `close()`.
- **TCP Client:** `socket()` -> `connect()` -> `send()` / `recv()` -> `close()`.
- **UDP:** `socket()` -> `bind()` (server) -> `recvfrom()` / `sendto()` -> `close()`.

### 4.1. Syscall, tín hiệu, địa chỉ & DNS (`R4.1`)

- Kiểm tra giá trị trả về của mọi syscall mạng; lặp lại khi `errno == EINTR` **trừ `close()`** (trên Linux, `close()` đã đóng fd kể cả khi trả `EINTR`, retry có thể đóng nhầm fd của luồng khác).
- Với non-blocking socket, `EAGAIN` / `EWOULDBLOCK` không phải lỗi nghiêm trọng: dừng vòng lặp hiện tại và chờ sự kiện tiếp theo.
- Bỏ qua `SIGPIPE` (`signal(SIGPIPE, SIG_IGN)` hoặc truyền `MSG_NOSIGNAL` vào `send()`) để server không chết đột ngột khi ghi vào kết nối đã đóng.
- Bật `SO_REUSEADDR` trước `bind()` để khởi động lại server ngay mà không vướng `TIME_WAIT`.
- Chuyển byte order bằng `htons`/`htonl`/`ntohs`/`ntohl`; chuyển IP bằng `inet_pton`/`inet_ntop`; phân giải tên miền bằng `getaddrinfo`/`freeaddrinfo` (không dùng `inet_addr`, `inet_ntoa`, `gethostbyname`, `gethostbyaddr`).
- Gọi `fflush(stdout)` sau các dòng in kết quả quan trọng khi chương trình chạy qua pipe hoặc bộ tự chấm (`grade.py`).

### 4.2. Đặc thù TCP (`SOCK_STREAM`, `R4.2`)

- **Dòng byte không bảo toàn ranh giới:** 1 lần `send()` có thể bị tách hoặc gộp thành nhiều lần `recv()`. Luôn xử lý partial read/write bằng vòng lặp (`send_all()` / `recv_all()`) hoặc state buffer.
- **Đóng khung bản tin rõ ràng:** dùng ký tự phân cách (`\n`) hoặc header độ dài cố định/văn bản.
- **Không truyền `struct` C thô qua mạng:** struct có padding phụ thuộc compiler và byte order phụ thuộc CPU; luôn serialize từng trường tường minh (network byte order cho giao thức nhị phân hoặc định dạng văn bản).
- **EOF bình thường:** `recv() == 0` nghĩa là đầu kia đã đóng chiều ghi (FIN).

### 4.3. Đặc thù UDP (`SOCK_DGRAM`, `R4.3`)

- Mỗi `recvfrom()` đọc tối đa 1 datagram (phần vượt kích thước buffer sẽ bị cắt bỏ).
- Lưu `struct sockaddr_in client_addr` từ mỗi `recvfrom()` để phản hồi đúng `(IP, port)` qua `sendto()`.
- Luôn gán lại `socklen_t addr_len = sizeof(client_addr);` ngay trước **mỗi lần** gọi `recvfrom()`.
- Phân biệt phiên client theo cặp `(IP, port)`.

### 4.4. Đa tiến trình (`fork()`, `R4.4`) & Đa luồng (`pthread`, `R4.5`)

- **Đa tiến trình (`fork()`):**
  - Cài đặt handler `SIGCHLD` qua `sigaction()` với cờ `SA_RESTART | SA_NOCLDSTOP`.
  - Trong signal handler: **lưu và khôi phục `errno`**, tuyệt đối không gọi hàm không async-signal-safe (`printf`, `perror`, `malloc`), thu gom toàn bộ tiến trình con đã kết thúc bằng `waitpid(-1, NULL, WNOHANG)`.
  - Ngay sau `fork()`: tiến trình con đóng `listen_fd`, tiến trình cha đóng `conn_fd`.
- **Đa luồng (`pthread`):**
  - Truyền tham số qua vùng nhớ cấp phát heap hoặc slot cố định trong mảng; **cấm** truyền `&conn_fd` (biến stack trong vòng lặp `accept()` gây race condition).
  - Đặt `PTHREAD_CREATE_DETACHED` (hoặc gọi `pthread_detach()` / `pthread_join()`) để không rò rỉ tài nguyên luồng.
  - Bảo vệ dữ liệu chia sẻ bằng `pthread_mutex_t` và đảm bảo `pthread_mutex_unlock()` trên mọi nhánh thoát.

```c
/* Bao toan errno va chi dung ham async-signal-safe trong SIGCHLD handler */
static void handle_sigchld(int sig_num) {
    (void)sig_num;
    int saved_errno = errno;

    while (1) {
        pid_t child_pid = waitpid(-1, NULL, WNOHANG);
        if (child_pid <= 0) {
            break;
        }
    }
    errno = saved_errno;
}
```

### 4.5. I/O Multiplexing (`select()` / `poll()`) & Non-blocking (`R4.6`)

- **`select()`:**
  - Kiểm tra `fd < FD_SETSIZE` trước `FD_SET()`.
  - Sao chép tập `fd_set` gốc, đặt lại `struct timeval` và truyền `max_fd + 1` ở mỗi vòng lặp (cập nhật `max_fd` khi mở/đóng fd).
  - Gỡ `fd` khỏi cả tập đọc và tập ghi (`FD_CLR`) trước `close(fd)` để tránh `EBADF`.
- **`poll()`:**
  - Kiểm tra `POLLIN` trước `POLLHUP`/`POLLERR` để đọc nốt dữ liệu còn tồn trong kernel buffer trước khi đóng kết nối.
  - Xử lý `POLLNVAL` và đánh dấu slot không dùng là `fds[i].fd = -1`.
  - Đảm bảo công bằng giữa các client (giới hạn khối lượng xử lý mỗi lượt) và chọn `timeout` (`0` khi còn dữ liệu tồn cần xử lý tiếp, `-1` hoặc thời gian chờ idle khi rảnh).
- **Non-blocking I/O:**
  - Drain `accept()` và `recv()` trong vòng lặp tới khi gặp `EAGAIN` / `EWOULDBLOCK`.
  - Áp dụng backpressure (tạm ngừng đọc khi hàng đợi ghi của client đầy) để 1 client chậm không làm cạn RAM/CPU.
  - Đóng kết nối trì hoãn sau khi xả hết thông báo lỗi đang chờ gửi; xóa file đang ghi dở (`remove()`) nếu client ngắt giữa chừng.
  - Với non-blocking `connect()`, khi gặp `EINPROGRESS` cần chờ `POLLOUT` rồi kiểm tra `SO_ERROR` bằng `getsockopt()`.

---

## R5. Định dạng, đặt tên, chú thích, Doxygen & Makefile

### 5.1. Định dạng & Đặt tên (`R5.1`)

- Thụt lề **4 spaces** (không dùng Tab), ngoặc nhọn K&R (`{` cùng dòng), tối đa **100 ký tự/dòng**, không magic numbers.
- Thống nhất toàn dự án:
  - **Biến và hàm:** `snake_case` (tránh tên 1 ký tự như `s`, `c`, `n`, `tmp`, chỉ dùng `i`, `j`, `k` cho biến đếm vòng lặp).
  - **Hằng số (`#define`) và giá trị `enum`:** `UPPER_SNAKE_CASE`.
  - **Kiểu `typedef struct` / `typedef enum`:** `PascalCase` (tránh hậu tố `*_t` vì POSIX dành riêng).
- **Quy ước tên định danh mạng:**
  - TCP server: `listen_fd`, `client_fd` hoặc `conn_fd`.
  - UDP / client: `server_fd`, `client_fd`.
  - Địa chỉ & bộ đếm byte: `server_addr`, `client_addr`, `bytes_recv`, `bytes_sent`.

```c
/* Nen dung */
#define SERVER_PORT     5500
#define BUFFER_SIZE     1024
#define LISTEN_BACKLOG  16

typedef struct {
    int conn_fd;
    struct sockaddr_in client_addr;
} ClientSession;

int listen_fd = -1;
ssize_t bytes_recv = 0;

/* Khong nen dung */
#define PORT 5500
typedef struct { int fd; } client_session_t;
int s, c, n;
```

### 5.2. Chú thích & Doxygen (`R5.2`)

Toàn bộ chú thích trong mã nguồn (`.c` và `.h`) viết **tiếng Việt không dấu** để đồng nhất và tránh lỗi hiển thị trên terminal Linux/WSL.

- **Nguyên tắc "Comment the WHY, not the WHAT":** chỉ giải thích lý do thiết kế, bất biến ngầm, hoặc bẫy hệ điều hành mà đọc code không tự thấy ngay; không diễn giải lại từng dòng lệnh hiển nhiên; luôn sửa comment đồng bộ khi đổi logic.
- **Trong file `.c`:** chỉ dùng comment **1 dòng `/* ... */`** (<= 100 ký tự). Không dùng `//`, không viết block comment nhiều dòng trong `.c`.
  - *Nên viết:* `/* Doc POLLIN truoc POLLHUP de khong mat du lieu con ton trong kernel */`
  - *Không nên viết:* `/* Goi ham poll */` hoặc khối 5–6 dòng mô tả lại từng nhánh `if`.
- **Trong file `.h`:** mọi hàm public đều có docstring chuẩn **Doxygen nhiều dòng** (`/** ... */`, tiếng Việt không dấu) gồm `@brief`, `@param`, `@return`.

```c
/* Vi du Doxygen trong file header (.h) */

/**
 * @brief Gui toan bo du lieu qua TCP socket cho den khi du so byte yeu cau.
 *
 * Lap lai send() khi xay ra partial write hoac bi ngat boi EINTR.
 *
 * @param[in] socket_fd Socket descriptor dang ket noi.
 * @param[in] buffer Con tro vung nho chua du lieu can gui.
 * @param[in] length Tong so byte can gui di.
 * @return ssize_t Tong so byte da gui thanh cong, hoac -1 neu co loi mang.
 */
ssize_t send_all(int socket_fd, const void *buffer, size_t length);

/**
 * @brief Kiem tra tinh hop le va chuyen chuoi cong sang so nguyen (1 - 65535).
 *
 * @param[in] port_str Chuoi cong nhan tu tham so dong lenh.
 * @param[out] out_port Con tro luu gia tri cong sau khi xac thuc.
 * @return int 1 neu hop le, 0 neu khong hop le.
 */
int parse_port(const char *port_str, int *out_port);
```

### 5.3. Biên dịch sạch & `Makefile` (`R5.3`)

- Biên dịch trên Linux/WSL bằng GCC với cờ tối thiểu `-Wall -Wextra -O2` (đạt **0 cảnh báo**).
- Thêm `-pthread` vào `CFLAGS`/`LDFLAGS` khi bài tập dùng `pthread` (và các thư viện cần thiết khác như `-lm`, `-lcrypto` đặt sau danh sách file `.o`/`.c`).
- Mỗi thư mục bài tập có `Makefile` gồm tối thiểu các target `all`, `clean`, `zip` (đóng gói sạch mã nguồn + `Makefile`, không kèm binary hay thư mục output tạm) và khai báo `.PHONY`.

```makefile
CC       = gcc
CFLAGS   = -Wall -Wextra -O2
LDFLAGS  =
ZIP_NAME = HoTen_MSSV_HWX.zip

COMMON_SRCS = protocol.c
COMMON_HDRS = protocol.h

all: server client

server: server.c $(COMMON_SRCS) $(COMMON_HDRS)
	$(CC) $(CFLAGS) -o $@ server.c $(COMMON_SRCS) $(LDFLAGS)

client: client.c $(COMMON_SRCS) $(COMMON_HDRS)
	$(CC) $(CFLAGS) -o $@ client.c $(COMMON_SRCS) $(LDFLAGS)

clean:
	rm -rf server client *.o

zip: clean
	rm -f $(ZIP_NAME)
	python3 -c "import zipfile; z = zipfile.ZipFile('$(ZIP_NAME)', 'w', zipfile.ZIP_DEFLATED); [z.write(f) for f in ('Makefile', 'protocol.h', 'protocol.c', 'server.c', 'client.c')]; z.close()"

.PHONY: all clean zip
```
