---
trigger: glob
globs: "*.c, *.h, **/*.c, **/*.h"
description: "Checklist quy chuan bat buoc cho ma C (IT4062): luong dieu khien, cu phap tuong minh, an toan bo nho/mang, dinh dang va bien dich sach"
---

# C Best Practices Checklist - IT4062 Lập Trình Mạng

Quy chuẩn bắt buộc cho mọi file `.c` và `.h` tạo mới hoặc chỉnh sửa. Giải thích chi tiết, ví dụ đúng/sai, Doxygen và mẫu `Makefile` xem tại [CONVENTIONS.md](../../CONVENTIONS.md) (ánh xạ 1-1 theo mã `R1`–`R5`).

---

## R1. Đơn giản hóa luồng điều khiển

- **[R1.1] `switch`/`case` cho nhánh rời rạc:** từ **3 giá trị rời rạc trở lên** của `enum`, `int`, `char` dùng `switch`/`case` thay chuỗi `if`/`else if`. Mỗi nhánh kết thúc bằng `break;` hoặc `return;`, chỉ fall-through khi ghi `/* fallthrough */`, và luôn có `default:`.
- **[R1.2] Bảng tra cứu `static const`:** từ **4 cặp ánh xạ cố định trở lên** (mã lỗi -> thông báo, tên lệnh -> enum/handler) dùng mảng `static const` với designated initializer (`{ .field = val }`) và vòng lặp ngắn.
- **[R1.3] Thân hàm phẳng bằng guard clause:** kiểm tra lỗi/biên trước và thoát sớm (`return`, `continue`, `break`) để giữ **độ lồng <= 3 tầng**; bỏ `else` thừa sau lệnh nhảy thoát; tránh phủ định kép (`!is_not_valid`, `!(a != b)`).
- **[R1.4] Tránh biến cờ (`flag`) thừa:** `return`/`break` trực tiếp khi đã rõ kết quả; dùng 1 `enum` trạng thái thay cho nhiều biến `int` cờ loại trừ nhau.
- **[R1.5] YAGNI & tách hàm hợp lý:** tách hàm theo trách nhiệm đơn khi hàm dài (mốc định hướng **~50–60 dòng**) hoặc ôm nhiều giai đoạn độc lập; không tạo wrapper 2–3 dòng vô nghĩa; gom logic lặp thành hàm `static` dùng chung.
- **[R1.6] Dọn tài nguyên không dùng `goto`:** 1–2 tài nguyên cục bộ thì đóng trực tiếp trước mỗi `return` sớm; từ 3 tài nguyên mở tuần tự trở lên thì gom vào `struct` kèm 1 hàm `destroy_xxx()`/`close_xxx()` duy nhất hoặc tách hàm con nhận tài nguyên đã mở. Không lồng `if` nhiều tầng chỉ để dọn ở cuối hàm.

---

## R2. Cú pháp C tường minh

- **[R2.1] Một hành động có side-effect mỗi dòng & báo lỗi đúng cơ chế:** tách riêng từng system call, hàm I/O hoặc hàm parse ra câu lệnh độc lập rồi kiểm tra lỗi ngay bên dưới; không gộp nhiều lời gọi có side-effect vào chung `if (... || ...)` hay `if (... && ...)` (biểu thức thuần đọc như kiểm tra `NULL`/điều kiện biên được phép gộp). Báo lỗi đúng API:
  - Syscall / hàm đặt `errno` (`socket`, `bind`, `fopen`, ...): `perror("<ten_ham>")` hoặc `strerror(errno)`.
  - `pthread_*`: kiểm tra mã trả về `rc != 0`, dùng `strerror(rc)` (không đặt `errno`).
  - `getaddrinfo()`: kiểm tra `rc != 0`, dùng `gai_strerror(rc)`.
  - `inet_pton()`: `1` hợp lệ, `0` sai định dạng chuỗi IP (không có `errno`), `-1` lỗi (`perror`).
  - `fread()`: trả về `0` ở cả EOF lẫn lỗi -> phân biệt bằng `ferror(fp)` và `feof(fp)` (không `perror` khi EOF).
- **[R2.2] Điều kiện và chỉ số mảng thuần đọc:** không đặt phép gán (`=`) hoặc tăng/giảm (`++`, `--`) bên trong `if`/`while` hay chỉ số mảng (`arr[i++]`); luôn tách ra dòng riêng (riêng header của `for` như `for (size_t i = 0; i < n; i++)` được phép).
- **[R2.3] Rẽ nhánh tường minh:** chỉ dùng `if`/`else` hoặc `switch`/`case`; luôn có ngoặc nhọn `{}` cho cả thân 1 dòng; không dùng toán tử ba ngôi `?:` và không dùng `goto`.
- **[R2.4] Vòng lặp vô hạn thống nhất:** dùng `while (1)` (không dùng `for (;;)`).
- **[R2.5] Khởi tạo `struct` rõ ràng:** dùng `{0}` hoặc designated initializer (`{ .field = val }`) cho `struct` cục bộ và bảng hằng `static const`; dùng `memset(&s, 0, sizeof(s))` khi reset `struct` đã tồn tại hoặc khởi tạo struct mạng (`struct sockaddr_in`) để xóa sạch padding byte; không khởi tạo theo vị trí `{ a, b }`.
- **[R2.6] Không dùng cú pháp mẹo:** không dùng toán tử phẩy `,` để ghép nhiều câu lệnh; không viết macro trick (hằng số dùng `#define` đơn giản hoặc `enum`; logic dùng hàm `static`).

---

## R3. An toàn bộ nhớ, chuỗi, kiểu dữ liệu & Biên tin cậy

- **[R3.1] Hàm chuỗi/nhập liệu có giới hạn độ dài:** dùng `snprintf`, `fgets`, `memcpy`, `strnlen`, `strncmp`, `memcmp`. Cấm `gets`, `strcpy`, `sprintf`, `strcat`, `scanf("%s")`, `sscanf("%s")` không giới hạn độ rộng; tránh `strncpy` (không đảm bảo `'\0'`). Khi dùng `fgets()`, xử lý cắt `'\n'` và trường hợp dòng vượt kích thước buffer.
- **[R3.2] Parse số & kiểm tra cắt cụt:** dùng `strtol`/`strtoul` với `errno = 0`, `endptr` và kiểm tra miền giá trị (chặn khoảng trắng đầu hoặc dấu `+`/`-` nếu giao thức yêu cầu thuần chữ số); cấm `atoi`/`atol`. Luôn kiểm tra `snprintf` (`written < 0 || (size_t)written >= sizeof(buf)`).
- **[R3.3] Cấp phát động & chống tràn số:** kiểm tra `malloc`/`calloc != NULL`; luôn nhận kết quả `realloc` vào con trỏ tạm trước khi gán lại con trỏ gốc; áp trần kích thước tối đa (`MAX_*`) trước khi cấp phát hoặc nhân đôi buffer (`cap * 2`) để tránh integer overflow và DoS.
- **[R3.4] Giải phóng tài nguyên đối xứng:** mọi `socket`/`accept`/`fopen`/`popen`/`malloc` đều được giải phóng trên cả nhánh lỗi lẫn nhánh thoát thường; gán lại `ptr = NULL` hoặc `fd = -1` ngay sau khi đóng/giải phóng.
- **[R3.5] Đúng kiểu & tránh UB:** dùng `size_t` cho kích thước/chỉ số (kiểm tra `a >= b` trước khi trừ `a - b`), `ssize_t` cho `recv`/`send`/`read`/`write` (gán vào `ssize_t` trước khi so sánh `< 0`), `socklen_t` cho độ dài địa chỉ, `uint16_t`/`uint32_t` cho trường mạng; ép `(unsigned char)` trước mọi hàm `<ctype.h>`; dùng `const` cho con trỏ chỉ đọc; hàm không tham số khai báo tường minh `(void)`.
- **[R3.6] Cấu trúc module `.h`/`.c` & an toàn đầu vào mạng:**
  - File `.h`: có include guard `#ifndef NAME_H` / `#define NAME_H` / `#endif /* NAME_H */`, chỉ `#include` header phục vụ khai báo của chính nó, chỉ khai báo kiểu/hằng/prototype (không định nghĩa biến toàn cục hay hàm thường).
  - File `.c`: hàm/biến nội bộ đánh dấu `static`; cờ chia sẻ với signal handler khai báo `volatile sig_atomic_t`.
  - Biên tin cậy mạng: chuẩn hóa tên file nhận từ mạng để chống path traversal (`../`, đường dẫn tuyệt đối); không truyền trực tiếp chuỗi chưa kiểm soát vào `popen()`/`system()`.

---

## R4. Lập trình Mạng POSIX (IT4062)

- **[R4.1] Syscall, tín hiệu, byte order & DNS:**
  - Kiểm tra mọi syscall mạng; lặp lại khi `errno == EINTR` **ngoại trừ `close()`** (không retry `close()` trên Linux).
  - Non-blocking: dừng vòng lặp đọc/ghi và chờ sự kiện khi `errno == EAGAIN || errno == EWOULDBLOCK`.
  - Bỏ qua `SIGPIPE` (`signal(SIGPIPE, SIG_IGN)` hoặc `MSG_NOSIGNAL`); bật `SO_REUSEADDR` trước `bind()`.
  - Dùng `htons`/`htonl`/`ntohs`/`ntohl`, `inet_pton`/`inet_ntop` (cấm `inet_addr`/`inet_ntoa`), `getaddrinfo`/`freeaddrinfo` (cấm `gethostbyname`/`gethostbyaddr`).
  - Gọi `fflush(stdout)` khi chương trình in kết quả qua pipe hoặc chạy cùng script tự chấm.
- **[R4.2] TCP (`SOCK_STREAM`):** luôn xử lý partial `send`/`recv` (`send_all`/`recv_all` hoặc state buffer); đóng khung bản tin rõ ràng (delimiter `\n` hoặc header độ dài); không `send()`/`recv()` trực tiếp `struct` C thô qua mạng (dính padding & endianness); xử lý `recv() == 0` là EOF bình thường.
- **[R4.3] UDP (`SOCK_DGRAM`):** lưu `struct sockaddr_in` từ mỗi `recvfrom()` để phản hồi đúng `(IP, port)` qua `sendto()`; luôn đặt lại `socklen_t addr_len = sizeof(client_addr)` trước mỗi `recvfrom()`; định danh phiên theo cặp `(IP, port)`.
- **[R4.4] Đa tiến trình (`fork()`):** bắt `SIGCHLD` qua `sigaction` (`SA_RESTART | SA_NOCLDSTOP`); trong handler phải **lưu/khôi phục `errno`**, chỉ gọi hàm async-signal-safe (cấm `printf`/`perror`/`malloc`), thu gom zombie bằng vòng lặp `while (1)` gọi `waitpid(-1, NULL, WNOHANG)` và `break` khi `<= 0`. Ngay sau `fork()`: con đóng `listen_fd`, cha đóng `conn_fd`.
- **[R4.5] Đa luồng (`pthread`):** truyền tham số qua heap hoặc slot cố định (cấm truyền `&conn_fd` trên stack vòng lặp); dùng `PTHREAD_CREATE_DETACHED` / `pthread_detach()` hoặc `pthread_join()`; bảo vệ dữ liệu dùng chung bằng `pthread_mutex_t` và unlock trên mọi nhánh thoát.
- **[R4.6] `select()` / `poll()` & Non-blocking:**
  - `select()`: kiểm tra `fd < FD_SETSIZE` trước `FD_SET`; sao chép `fd_set` gốc, đặt lại `struct timeval` và truyền `max_fd + 1` mỗi vòng lặp (cập nhật `max_fd` khi thêm/đóng fd); gọi `FD_CLR` ở cả tập đọc/ghi trước `close()`.
  - `poll()`: kiểm tra `POLLIN` trước `POLLHUP`/`POLLERR` để đọc hết dữ liệu tồn trong kernel; xử lý `POLLNVAL`, đánh dấu slot trống `fd = -1`; giữ công bằng giữa các client và chọn `timeout` phù hợp khi còn dữ liệu tồn.
  - Non-blocking: drain `accept()`/`recv()` tới `EAGAIN`/`EWOULDBLOCK`; áp backpressure khi hàng đợi ghi đầy; xả hết thông báo lỗi rồi mới đóng kết nối; xóa file ghi dở (`remove()`) khi client ngắt giữa chừng; với non-blocking `connect()`, kiểm tra `EINPROGRESS` và xác nhận `SO_ERROR` qua `getsockopt()`.

---

## R5. Định dạng, đặt tên, chú thích & Biên dịch

- **[R5.1] Định dạng & đặt tên (thống nhất toàn repo):**
  - Thụt lề **4 spaces** (không Tab), ngoặc nhọn K&R, tối đa **100 ký tự/dòng**, không magic numbers.
  - Biến và hàm: `snake_case` (tránh tên 1 ký tự trừ `i`, `j`, `k`).
  - Hằng `#define` và giá trị `enum`: `UPPER_SNAKE_CASE`.
  - Kiểu `typedef struct`/`enum`: `PascalCase` (tránh hậu tố `*_t` do POSIX dành riêng).
- **[R5.2] Chú thích & Doxygen (tiếng Việt không dấu toàn bộ mã nguồn):**
  - File `.c`: chỉ dùng comment 1 dòng `/* ... */` (<= 100 ký tự, tiếng Việt không dấu) giải thích **WHY** ở điểm dễ bẫy/bất biến ngầm; không dùng `//`, không viết block comment nhiều dòng trong `.c`; cập nhật comment đồng bộ khi đổi logic.
  - File `.h`: dùng Doxygen nhiều dòng `/** ... */` (tiếng Việt không dấu) cho mọi hàm public (`@brief`, `@param`, `@return`).
- **[R5.3] Biên dịch sạch & `Makefile`:** biên dịch 0 cảnh báo với `gcc -Wall -Wextra -O2` (thêm `-pthread` khi dùng đa luồng); `Makefile` có các target chuẩn `all`, `clean`, `zip` và `.PHONY` theo mẫu ở [CONVENTIONS.md](../../CONVENTIONS.md).

---

### Bảng đối chiếu nhanh Anti-pattern -> Cách viết đúng

| Không nên viết | Nên viết |
| :--- | :--- |
| Chuỗi `if (s == A) ... else if (s == B) ... else if (s == C)` | `switch (s)` với từng `case`, `break;`, `default:` (`R1.1`) |
| `>= 4` nhánh `if (strcmp(cmd, ...) == 0)` | Mảng `static const` + vòng lặp tra cứu (`R1.2`) |
| `if (ok) { ... 30 dong ... } else { return -1; }` | `if (!ok) { return -1; }` rồi viết thân chính phẳng (`R1.3`) |
| `if ((fd = socket(...)) < 0 \|\| bind(...) < 0)` | Tách từng syscall ra dòng riêng, kiểm tra lỗi riêng (`R2.1`) |
| `buf[idx++] = cond ? a : b;` | Dùng `if`/`else` tách biến rồi tăng `idx++;` ở dòng riêng (`R2.2`, `R2.3`) |
| `client->buf = realloc(client->buf, cap);` | Gán vào con trỏ tạm `grown`, kiểm tra `!= NULL` rồi mới gán (`R3.3`) |
| `perror("pthread_create")` hoặc `perror("getaddrinfo")` | `fprintf(stderr, "...: %s\n", strerror(rc))` / `gai_strerror(rc)` (`R2.1`) |
| `send(fd, &my_struct, sizeof(my_struct), 0)` | Serialize từng trường theo network byte order hoặc văn bản (`R4.2`) |
