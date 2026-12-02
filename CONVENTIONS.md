# Coding Conventions - IT4062: Lập Trình Mạng

Tài liệu quy chuẩn lập trình chung áp dụng cho toàn bộ các bài tập thực hành môn Lập Trình Mạng (IT4062).

---

## 1. Naming & Constants (Đặt tên & Khai báo Hằng số)

- **Nguyên tắc cốt lõi:** Tên gọi phải giúp người đọc hiểu ngay vai trò, phạm vi và kiểu tài nguyên.
  - **Hằng số (`#define` / `const`):** Sử dụng `UPPER_SNAKE_CASE` (ví dụ: `SERVER_PORT`, `BUFFER_SIZE`, `LISTEN_BACKLOG`, `MAX_ATTEMPTS`).
  - **Biến và Hàm:** Sử dụng `camelCase` hoặc `snake_case` một cách nhất quán trong toàn bộ file; tên phải thể hiện rõ hành động hoặc đối tượng.
  - **Tránh tên mơ hồ:** Tuyệt đối tránh các tên biến 1 ký tự hoặc chung chung (`s`, `c`, `tmp`, `x`, `n`) trừ các biến đếm vòng lặp thông thường (`i`, `j`, `k`).
  - **Phân biệt rõ định danh Socket:**
    - TCP Server: `listenSocket` (socket lắng nghe kết nối), `clientSocket` hoặc `connectionSocket` (socket giao tiếp với client cụ thể sau `accept()`).
    - UDP Server / Client: `serverSocket`, `clientSocket`.
    - Biến đếm byte: `bytesReceived`, `bytesSent`, `totalBytesRead`.

```c
// Nên dùng:
#define SERVER_PORT 5500
#define BUFFER_SIZE 1024
#define LISTEN_BACKLOG 10
#define MAX_FAILED_ATTEMPTS 3

int listenSocket;
int clientSocket;
ssize_t bytesReceived;
ssize_t bytesSent;
struct sockaddr_in serverAddress;
struct sockaddr_in clientAddress;

// Không nên dùng:
#define PORT 5500
int s, c, n;
```

---

## 2. Formatting & Code Structure (Định dạng & Cấu trúc Code)

- Sử dụng **4 spaces** để thụt lề; tuyệt đối không trộn lẫn giữa Tab và Spaces.
- Dấu mở ngoặc nhọn `{` đặt cùng dòng với câu lệnh điều khiển (`if`, `while`, `for`) hoặc khai báo hàm (K&R / One True Brace Style).
- Mỗi dòng lệnh ngắn gọn, giới hạn tối đa 100 ký tự để dễ đọc trên mọi màn hình.
- Cấu trúc hàm logic, phân tách rõ ràng các bước thiết lập mạng:
  - **TCP Server:** `socket()` → `setsockopt()` → `bind()` → `listen()` → `accept()` → `recv()` / `send()` → `close()`.
  - **TCP Client:** `socket()` → `connect()` → `send()` / `recv()` → `close()`.
  - **UDP:** `socket()` → `bind()` (phía server) → `recvfrom()` / `sendto()` → `close()`.

```c
// Chuẩn kiểm tra và khởi tạo socket:
listenSocket = socket(AF_INET, SOCK_STREAM, 0);
if (listenSocket == -1) {
    perror("socket");
    return EXIT_FAILURE;
}

// Thiết lập SO_REUSEADDR để tránh lỗi "Address already in use" khi restart server
int opt = 1;
if (setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
    perror("setsockopt SO_REUSEADDR");
    close(listenSocket);
    return EXIT_FAILURE;
}

// Gán địa chỉ server vào socket
if (bind(listenSocket, (struct sockaddr *)&serverAddress, sizeof(serverAddress)) == -1) {
    perror("bind");
    close(listenSocket);
    return EXIT_FAILURE;
}
```

### 2.1. Cú pháp C tường minh & Luồng logic tự nhiên

- **Tách từng lời gọi có side-effect:** mỗi system call, hàm I/O hoặc hàm phân tích cú pháp gọi trên dòng riêng và kiểm tra lỗi ngay sau đó với `perror("<tên_hàm>")` cụ thể; không gộp nhiều lời gọi có side-effect vào chung một `if (... || ...)`.
- **Giữ biểu thức điều kiện và chỉ số thuần đọc:** không nhét phép gán (`=`) hoặc tăng/giảm (`++`, `--`) vào trong `if`/`while` hay chỉ số mảng (`a[i++]`); luôn tách thành dòng lệnh riêng rõ ràng.
- **Chỉ dùng cú pháp C cơ bản, nhất quán:**
  - Mọi rẽ nhánh viết bằng `if`/`else`; không dùng toán tử ba ngôi `?:` và không dùng `goto`.
  - Vòng lặp vô hạn viết thống nhất là `while (1)` (không dùng `for (;;)`).
  - Khởi tạo `struct` bằng `memset(&s, 0, sizeof(s))` rồi gán từng trường rõ tên; không khởi tạo kiểu vị trí `{ a, b }`.
  - Không dùng toán tử phẩy `,` để ghép nhiều câu lệnh, không viết macro trick khó đọc.
- **Luồng điều khiển tuần tự, dễ theo dõi:** ưu tiên kiểm tra điều kiện lỗi và thoát sớm (`return`/`continue`/`break`) để tránh lồng nhiều tầng `if`/`else`, tránh phủ định kép, và tách hàm phụ khi một hàm xử lý quá nhiều nhánh hoặc trạng thái.

```c
// Nên dùng:
struct timeval timeoutVal;
memset(&timeoutVal, 0, sizeof(timeoutVal));
timeoutVal.tv_sec = idleSec;
timeoutVal.tv_usec = 0;

while (1) {
    size_t bytesRead = fread(chunkBuf, 1, sizeof(chunkBuf), filePtr);
    if (bytesRead == 0) {
        break;
    }
    if (sendAll(clientSocket, chunkBuf, bytesRead) < 0) {
        sendFailed = 1;
        break;
    }
}

size_t writeLen = remaining;
if (avail < remaining) {
    writeLen = avail;
}

// Không nên dùng:
struct timeval timeoutVal = { idleSec, 0 };
for (;;) {
    while ((bytesRead = fread(chunkBuf, 1, sizeof(chunkBuf), filePtr)) > 0) {
        if (setsockopt(...) < 0 || bind(...) < 0 || listen(...) < 0) {
            perror("setup");
        }
    }
}
size_t writeLen = (avail < remaining) ? avail : remaining;
safeName[writeIdx++] = isSafe ? (char)chVal : '_';
if (--nready <= 0) {
    break;
}
```

---

## 3. Socket Programming Conventions (Quy ước Lập trình Socket)

### 3.1. Xử lý lỗi & Trả về

- **Luôn kiểm tra giá trị trả về** của mọi lời gọi hệ thống (system call): `socket()`, `bind()`, `listen()`, `accept()`, `connect()`, `recv()`, `send()`, `recvfrom()`, `sendto()`, `close()`.
- Khi system call trả về lỗi (`-1`), sử dụng `perror()` hoặc `strerror(errno)` để in chi tiết nguyên nhân lỗi ra `stderr`.
- Luôn giải phóng tài nguyên mạng (`close(sock)`) và bộ nhớ (`free()`) trước khi thoát hoặc xử lý lỗi rẽ nhánh.

### 3.2. Byte Order & Địa chỉ Mạng

- Chuyển đổi số hiệu cổng và địa chỉ sang Network Byte Order (Big-Endian):
  - Cổng: `htons(port)` (Host to Network Short), `ntohs(port)`.
  - Địa chỉ IP: Sử dụng `inet_pton()` và `inet_ntop()` để chuyển đổi giữa chuỗi văn bản và cấu trúc `in_addr`, không dùng các hàm cũ/lỗi thời như `inet_addr()`.
- Tuyệt đối không dùng "hằng số ma thuật" (magic numbers): luôn định nghĩa qua `#define` hoặc `enum`.

### 3.3. Đặc thù Giao thức TCP (`SOCK_STREAM`)

- **Bản chất dòng byte (Stream-oriented):** TCP không bảo toàn ranh giới thông điệp. Một lần `send()` phía gửi có thể bị phân mảnh hoặc gộp thành nhiều lần `recv()` phía nhận.
- **Xử lý Partial Read/Write:**
  - Không bao giờ giả định một lần gọi `recv()` hay `send()` sẽ nhận/gửi đủ toàn bộ thông điệp.
  - Phải hiện thực cơ chế gửi/nhận đủ qua vòng lặp (hàm `send_all()` / `recv_all()`).
- **Đóng khung thông điệp (Application-level Framing):**
  - Cần quy định ranh giới gói tin ứng dụng rõ ràng: hoặc sử dụng ký tự phân cách (ví dụ ký tự `\n`), hoặc đính kèm độ dài thông điệp ở phần Header (ví dụ: `STR <len>\n` hoặc cấu trúc fixed header có trường `uint32_t length`).
- **Nhận diện đóng kết nối:** Khi `recv()` trả về `0`, đó là tín hiệu Client đã đóng kết nối (EOF / FIN) bình thường.

### 3.4. Đặc thù Giao thức UDP (`SOCK_DGRAM`)

- **Bản chất Datagram:** UDP bảo toàn trọn vẹn ranh giới gói tin. Mỗi lần `recvfrom()` đọc trọn vẹn 1 datagram hoặc bị cắt ngắn nếu bộ đệm quá nhỏ.
- **Tính phi kết nối (Connectionless):**
  - Phía Server không có `accept()` hay socket riêng cho từng client.
  - Server phải lưu giữ `struct sockaddr_in clientAddr` từ mỗi gói tin nhận được qua `recvfrom()` để phản hồi lại chính xác địa chỉ và ephemeral port đó qua `sendto()`.
  - Phân biệt phiên (session) giữa các client thông qua cặp `(Client_IP, Client_Port)`.

---

## 4. Commenting Guidelines (Quy ước Chú thích)

- **Nguyên tắc "Comment the WHY, not the WHAT":**
  - Chỉ giải thích **lý do** hoặc **bẫy/bất biến ngầm** mà đọc mã lệnh không tự suy ra ngay được; không diễn giải lại từng bước mã lệnh đã tự tường minh.
  - _Nên viết:_ `/* Tranh Zombie process bang cach bat SIGCHLD va goi waitpid() */`
  - _Không nên viết:_ `/* Goi ham signal */` hoặc block 5–6 dòng liệt kê lại từng nhánh `if`.
- **Ngắn gọn trong 1 dòng (quy chuẩn mã C `.c`):**
  - Mỗi chú thích trong file `.c` gói gọn **trong 1 dòng** `/* ... */` (≤ 100 ký tự), viết **tiếng Việt không dấu** (đồng nhất toàn dự án, tránh lỗi font trên terminal Linux/WSL).
  - Không viết block comment nhiều dòng trong thân file `.c` (chú thích nhiều dòng chỉ dùng cho Doxygen ở file `.h`).
  - Luôn cập nhật đồng bộ comment khi đổi logic (ví dụ: đổi `select()` sang `poll()`).
- **Chỉ chú thích khi thật sự cần — các điểm phức tạp/dễ dính bẫy:**
  - Điều kiện bật/tắt sự kiện (`POLLIN`/`POLLOUT`), `timeout` (`0` vs `-1`), và thứ tự xử lý sự kiện (`POLLIN` trước `POLLHUP`) trong `poll()`/`select()`.
  - Cơ chế backpressure, fairness (`MAX_REQ_PER_TICK`, `more_work`) và trần bộ đệm chống tràn RAM.
  - Điều kiện biên giao thức/tài nguyên: lệnh lỗi nhưng giữ kết nối (ví dụ `STR 0`), đóng kết nối trì hoãn sau khi xả hết `out_buf`, xóa file dở dang khi client ngắt giữa chừng, bỏ qua `SIGPIPE`, drain `accept()` tới `EAGAIN`.
  - **Không comment** các logic đơn giản, chuẩn mực quen thuộc (`enum`/struct tự rõ nghĩa, vòng lặp `realloc x2`, `memchr`/`memmove`, `fwrite`, nhánh `recv == 0` / `EAGAIN` thông thường).

---

## 5. Doxygen Docstrings (Chuẩn tài liệu hóa hàm)

Mọi hàm tiện ích trong file header (`.h`) hoặc hàm xử lý quan trọng cần có chú thích chuẩn Doxygen:

```c
/**
 * @brief Gửi toàn bộ dữ liệu qua TCP socket cho đến khi đủ số byte yêu cầu.
 *
 * Do send() có thể gửi ít hơn số byte mong muốn, hàm này lặp lại send()
 * cho đến khi gửi hết buffer hoặc gặp lỗi đường truyền.
 *
 * @param[in] socketFd Socket descriptor đang kết nối.
 * @param[in] buffer Con trỏ vùng nhớ chứa dữ liệu cần gửi.
 * @param[in] length Tổng số byte cần gửi đi.
 * @return ssize_t Tổng số byte đã gửi thành công, hoặc -1 nếu có lỗi mạng.
 */
ssize_t sendAll(int socketFd, const void *buffer, size_t length);

/**
 * @brief Kiểm tra tính hợp lệ và chuyển đổi chuỗi cổng sang số nguyên.
 *
 * @param[in] portString Chuỗi văn bản nhập từ tham số dòng lệnh.
 * @param[out] outPort Con trỏ lưu giá trị cổng nguyên sau khi xác thực.
 * @return int 1 nếu cổng nằm trong dải hợp lệ (1 - 65535), 0 nếu không hợp lệ.
 */
int validatePort(const char *portString, int *outPort);
```
