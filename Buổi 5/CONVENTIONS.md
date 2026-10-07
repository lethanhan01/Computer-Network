# Coding Conventions - IT4062 (Lập Trình Mạng)

## 1. Naming & Constants

- Đặt tên giúp người đọc hiểu ngay vai trò của đối tượng:
    - **Hằng số**: `UPPER_SNAKE_CASE` (ví dụ: `SERVER_PORT`, `BUFFER_SIZE`, `MAX_CLIENTS`, `MAX_ATTEMPTS`).
    - **Biến và Hàm**: `camelCase` hoặc `snake_case` nhất quán; tên thể hiện rõ loại tài nguyên hoặc hành động.
    - Tránh các tên ngắn, mơ hồ: `s`, `tmp`, `x`, `n` nếu không có ngữ cảnh rõ ràng.
    - Phân biệt rõ loại socket: `serverSocket`, `clientSocket`, `listeningSocket`.

```c
// Chuẩn khuyến nghị
#define DEFAULT_PORT 5500
#define BUFFER_SIZE 1024
#define MAX_FAILED_ATTEMPTS 3

int serverSocket;
int clientSocket;
int bytesReceived;
int bytesSent;
```

---

## 2. Formatting & Comments

- Dùng **4 spaces** để thụt lề; tuyệt đối không trộn lẫn tab và spaces.
- Dấu `{` đặt cùng dòng với câu lệnh điều khiển/hàm.
- Mỗi dòng lệnh nên ngắn gọn, dễ đọc, tránh biểu thức quá dài.
- Comment giải thích **"tại sao"** (why), không chỉ lặp lại **"làm gì"** (what).
- Comment theo từng bước xử lý mạng: `socket` -> `bind` -> `recvfrom` / `sendto` -> `close`.

```c
if ((serverSocket = socket(AF_INET, SOCK_DGRAM, 0)) == -1) {
    perror("socket");
    return EXIT_FAILURE;
}

// Gán địa chỉ server vào socket UDP
if (bind(serverSocket, (struct sockaddr *)&serverAddress, sizeof(serverAddress)) == -1) {
    perror("bind");
    return EXIT_FAILURE;
}
```

---

## 3. Socket Programming Conventions

- Luôn kiểm tra giá trị trả về của mọi lời gọi hệ thống mạng: `socket()`, `bind()`, `recvfrom()`, `sendto()`, `setsockopt()`, `close()`.
- Sử dụng hàm chuẩn chuyển đổi endianness: `htons()`, `ntohs()`, `htonl()`, `ntohl()`.
- Dùng `inet_pton()` / `inet_ntop()` thay cho các hàm cũ lỗi thời như `inet_addr()`.
- Không sử dụng hằng số ma thuật (magic numbers): luôn định nghĩa qua `#define`.
- Đối với UDP Socket (`SOCK_DGRAM`):
    - Nhận thức rõ tính chất phi kết nối (connectionless) và tính chất bảo toàn ranh giới gói tin datagram.
    - Luôn duy trì thông tin `struct sockaddr_in` của client để phân biệt phiên và phản hồi chính xác.

---

## 4. Doxygen Docstrings

Mọi hàm trong file header (`.h`) phải có chú thích chuẩn Doxygen:
```c
/**
 * @brief Kiểm tra và chuyển đổi chuỗi cổng sang số nguyên hợp lệ.
 * 
 * @param[in] portStr Chuỗi ký tự biểu diễn số hiệu cổng.
 * @param[out] outPort Con trỏ lưu giá trị cổng nguyên sau khi kiểm tra.
 * @return int 1 nếu cổng hợp lệ (1 - 65535), 0 nếu không hợp lệ.
 */
int parseAndValidatePort(const char *portStr, int *outPort);
```
