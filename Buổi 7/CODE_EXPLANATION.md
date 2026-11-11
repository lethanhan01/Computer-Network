# TÀI LIỆU GIẢI THÍCH CHI TIẾT MÃ NGUỒN (HW7 - IT4062)
## Truyền tệp lớn tin cậy qua TCP Socket bằng Cửa sổ trượt (Sliding Window)

---

## MỤC LỤC
1. [Tổng quan kiến trúc & Giao thức tầng ứng dụng](#1-tổng-quan-kiến-trúc--giao-thức-tầng-ứng-dụng)
2. [Cấu trúc khung tin & Thư viện mạng dùng chung (`proto.h` và `net.c`)](#2-cấu-trúc-khung-tin--thư-viện-mạng-dùng-chung-protoh-và-netc)
3. [Giải thích chi tiết các hàm trong Server (`server.c`)](#3-giải-thích-chi-tiết-các-hàm-trong-server-serverc)
   - [3.1. Cấu trúc dữ liệu `chunk_slot_t`](#31-cấu-trúc-dữ-liệu-chunk_slot_t)
   - [3.2. Hàm `sigchld_handler(int sig)`](#32-hàm-sigchld_handlerint-sig)
   - [3.3. Hàm `parse_int(const char *s, int *out)`](#33-hàm-parse_intconst-char-s-int-out)
   - [3.4. Hàm `is_alphanumeric_str(const char *str)`](#34-hàm-is_alphanumeric_strconst-char-str)
   - [3.5. Hàm `serve_client(...)`](#35-hàm-serve_client)
   - [3.6. Hàm `handle_file_transfer(...)` (5 Pha chi tiết)](#36-hàm-handle_file_transfer)
   - [3.7. Hàm `main(...)` của Server](#37-hàm-main-của-server)
   - [3.8. Trực quan hóa cơ chế Bộ đệm vòng (Circular Buffer)](#38-trực-quan-hóa-cơ-chế-bộ-đệm-vòng-circular-buffer)
4. [Giải thích chi tiết các hàm trong Client (`client.c`)](#4-giải-thích-chi-tiết-các-hàm-trong-client-clientc)
   - [4.1. Hàm `parse_int(const char *s, int *out)`](#41-hàm-parse_intconst-char-s-int-out)
   - [4.2. Hàm `trim_crlf(char *str)`](#42-hàm-trim_crlfchar-str)
   - [4.3. Hàm `extract_basename(const char *filepath)`](#43-hàm-extract_basenameconst-char-filepath)
   - [4.4. Hàm `send_chunk(...)`](#44-hàm-send_chunk)
   - [4.5. Hàm `handle_mode_1(int sock)`](#45-hàm-handle_mode_1int-sock)
   - [4.6. Hàm `handle_mode_2(...)` (5 Pha chi tiết)](#46-hàm-handle_mode_2)
   - [4.7. Hàm `main(...)` của Client](#47-hàm-main-của-client)
   - [4.8. Vết chạy từng bước Cửa sổ trượt & Fast Retransmit](#48-vết-chạy-từng-bước-cửa-sổ-trượt--fast-retransmit)
5. [Cơ chế tin cậy & 4 Quan hệ bất biến then chốt](#5-cơ-chế-tin-cậy--4-quan-hệ-bất-biến-then-chốt)
6. [Bộ câu hỏi phản biện bảo vệ bài tập (VIVA / Q&A)](#6-bộ-câu-hỏi-phản-biện-bảo-vệ-bài-tập-viva--qa)

---

## 1. Tổng quan kiến trúc & Giao thức tầng ứng dụng

### 1.1. Bối cảnh và mục tiêu bài toán
Trong các ứng dụng mạng cơ bản (như HW6), dữ liệu thường được truyền theo một mạch bằng cách nạp toàn bộ file vào RAM rồi gọi `send()`. Cách làm này sụp đổ ngay khi file vượt quá dung lượng RAM khả dụng (ví dụ truyền file 10GB - 100GB).
Tại **HW7**, chúng ta thiết kế và cài đặt một hệ thống truyền tệp lớn tin cậy đa tiến trình (*Concurrent TCP Server*) với các chuẩn mực kỹ thuật cao cấp:
1. **Dung lượng bộ nhớ RAM bị chặn tuyệt đối:**
   - Phía Client: Giữ mức $O(1)$ RAM, không đọc thừa dữ liệu, chỉ đọc đúng chunk 4096 byte cần gửi ngay tại thời điểm truyền bằng lệnh `pread()`.
   - Phía Server: Giữ mức $O(B)$ RAM, chỉ cấp phát mảng tròn gồm $B$ ô nhớ (`BufferChunks`), độc lập hoàn toàn với dung lượng file tải lên.
2. **Xây dựng cơ chế tin cậy ở tầng ứng dụng (Application-Level Reliability & Flow Control):**
   Mặc dù TCP cung cấp luồng byte tin cậy, HW7 mô phỏng và cài đặt trọn vẹn mô hình truyền tin cậy chuẩn của TCP ngay trong tầng ứng dụng:
   - Phân mảnh tệp tin thành các khối 4096 byte (`CHUNK_SIZE`), đánh số tuần tự (`seq = 0, 1, 2, ...`).
   - Kiểm tra tính toàn vẹn từng khung tin bằng mã kiểm dư `CRC32`.
   - Xác nhận biên nhận bằng cơ chế ACK tích lũy (`Cumulative ACK`).
   - Điều khiển luồng chống tràn bộ đệm bằng cửa sổ nhận công bố (`Advertised Receiver Window`).
   - Phục hồi mất gói tức thì bằng cơ chế Truyền lại nhanh (`Fast Retransmit`) khi nhận đủ 3 ACK trùng lặp (`3 Duplicate ACKs`).
   - Hẹn giờ truyền lại quá hạn (`RTO Timer`) với cơ chế nhân đôi thời gian chờ (`Exponential Backoff`).
   - Thăm dò định kỳ chống kẹt chết khi cửa sổ nhận bằng 0 (`Zero-Window Probing`).
   - Giả lập điều kiện mạng thực tế khắc nghiệt: Mất gói dữ liệu (`Loss%`), hỏng dữ liệu payload (`Corrupt%`), mất xác nhận phản hồi (`AckLoss%`), và độ trễ ghi đĩa định kỳ (`DrainMs`).

```mermaid
graph TD
    subgraph Client
        C1["File trên đĩa"] -->|"pread O(1) RAM"| C2["Cửa sổ trượt (base, next, edge)"]
        C2 -->|"Gửi với Loss% / Corrupt%"| C3["send_all qua TCP Socket"]
        C4["recv_all ACK / PROBE response"] --> C2
    end
    subgraph Server
        S1["recv_all qua TCP Socket"] -->|"Kiểm tra CRC32"| S2["Circular Buffer B slots"]
        S2 -->|"Ghi đĩa tuần tự DrainMs"| S3["File lưu trữ received_files"]
        S2 -->|"AckLoss%"| S4["Cumulative ACK / Window Update"]
    end
    C3 -->|"TCP Stream"| S1
    S4 -->|"TCP Stream"| C4
```

---

## 2. Cấu trúc khung tin & Thư viện mạng dùng chung (`proto.h` và `net.c`)

### 2.1. Định dạng khung tin chuẩn (Application Frame Format)
Tất cả các thông điệp trao đổi giữa Client và Server (ở cả Chế độ 1 và Chế độ 2) đều tuân thủ cấu trúc khung gồm **Header cố định 16 byte** và **Payload tùy biến ($0 \le \text{len} \le 4608$)**:

```text
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|     type      |     flags     |              wnd              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                              seq                              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                              len                              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                             crc32                             |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       payload (len bytes) ...                 |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Trường | Kiểu dữ liệu | Kích thước | Thứ tự byte | Ý nghĩa kỹ thuật |
| :--- | :---: | :---: | :---: | :--- |
| `type` | `uint8_t` | 1 byte | - | Loại bản tin (`T_STR`, `T_DATA`, `T_ACK`, `T_FBEGIN`, `T_FEND`, `T_FMD5`, `T_PROBE`, `T_ERR`, `T_LETTERS`, `T_DIGITS`). |
| `flags`| `uint8_t` | 1 byte | - | Các cờ điều khiển mở rộng (luôn thiết lập bằng `0`). |
| `wnd`  | `uint16_t`| 2 bytes| Big-Endian | Số lượng ô nhớ còn trống trong bộ đệm nhận của Server (chỉ mang ý nghĩa trong `T_ACK`, ở khung khác = 0). |
| `seq`  | `uint32_t`| 4 bytes| Big-Endian | Chỉ số tuần tự của chunk (`T_DATA`), số thứ tự chunk tiếp theo server mong đợi (`T_ACK`), hoặc tổng số chunk (`T_FEND`). |
| `len`  | `uint32_t`| 4 bytes| Big-Endian | Độ dài thực tế của payload (tối đa `MAX_PAYLOAD = 4608` byte). |
| `crc32`| `uint32_t`| 4 bytes| Big-Endian | Mã băm kiểm tra tính toàn vẹn tính trên 12 byte đầu header ghép cùng `len` byte payload. |

### 2.2. Các hàm mạng hạ tầng trong `net.c`

#### 1. `ssize_t send_all(int fd, const void *buf, size_t n)`
- **Mục đích:** Khắc phục triệt để hiện tượng ghi dở (*partial write*) của hàm `send()` trên socket TCP, đồng thời ngăn chặn chương trình bị crash bởi tín hiệu `SIGPIPE`.
- **Cơ chế:** Dùng vòng lặp `while (total < n)` tích lũy số byte đã gửi. Lệnh `send()` được gọi kèm cờ `MSG_NOSIGNAL` để khi kết nối bị phía đối diện đóng đột ngột, hàm sẽ trả về mã lỗi `-1` và gán `errno = EPIPE` thay vì làm tiến trình nhận `SIGPIPE` và chết ngay lập tức.

#### 2. `ssize_t recv_all(int fd, void *buf, size_t n)`
- **Mục đích:** Khắc phục triệt để hiện tượng đọc dở (*partial read*) trên dòng byte TCP Stream, đảm bảo nhận chính xác đủ $n$ byte dữ liệu trước khi bàn giao cho tầng trên.
- **Cơ chế:** Vòng lặp `while (total < n)` nhận liên tục. Trả về đúng $n$ khi thành công, trả về `0` nếu kết nối đóng ngay tại ranh giới bản tin (`total == 0`), và trả về `-1` nếu kết nối bị đứt gãy giữa chừng (`0 < total < n`).

#### 3. `size_t build_frame(uint8_t *out_buf, uint8_t type, uint16_t wnd, uint32_t seq, const void *payload, uint32_t len)`
- **Mục đích:** Đóng gói thông điệp thành mảng byte thô để gửi qua mạng theo chuẩn kiến trúc mạng độc lập (Network Byte Order - Big Endian).
- **Cơ chế:** Sử dụng macro dịch bit `put16` và `put32` để ghi các trường vào mảng 16 byte header. Tính mã CRC32 liên tục hai đoạn: 12 byte đầu tiên của header, sau đó nối tiếp qua `len` byte của payload, rồi ghi kết quả băm vào 4 byte cuối của header (offset 12 đến 15).

#### 4. `int recv_frame(int fd, frame_hdr_t *h, uint8_t *payload)`
> [!IMPORTANT]
> **Quy tắc sống còn chống mất ranh giới luồng TCP (Frame Boundary Preservation):**
> 1. Đọc đúng 16 byte header bằng `recv_all()`.
> 2. Giải mã các trường header bằng macro `get16` và `get32`.
> 3. Nếu `h->len > MAX_PAYLOAD`, trả về `RF_PROTO` (lỗi vi phạm giao thức).
> 4. Nếu `h->len > 0`, **bắt buộc phải gọi `recv_all()` đọc cạn sạch `len` byte payload ra khỏi socket** trước khi thực hiện so khớp mã CRC32!
> 5. Nếu mã kiểm dư CRC32 không khớp, hàm trả về `RF_CRC`. Nhờ việc payload đã được rút sạch khỏi bộ đệm socket của hệ điều hành, con trỏ đọc của luồng TCP vẫn đứng chính xác ở byte đầu tiên của khung tin tiếp theo, không làm sai lệch hay sụp đổ toàn bộ phiên làm việc.

---

## 3. Giải thích chi tiết các hàm trong Server (`server.c`)

### 3.1. Cấu trúc dữ liệu `chunk_slot_t`
```c
typedef struct {
    uint8_t  data[CHUNK_SIZE]; /* Dữ liệu nhị phân của chunk, tối đa 4096 byte */
    uint32_t len;              /* Độ dài thực tế (chunk cuối cùng có thể < 4096) */
    uint32_t seq;              /* Chỉ số chunk tuần tự thực tế đang lưu tại ô này */
    int      present;          /* Cờ trạng thái: 1 = ô có dữ liệu hợp lệ, 0 = ô trống */
} chunk_slot_t;
```
- **Phần 1 - Mục đích thiết kế & Bối cảnh kỹ thuật:** Đại diện cho một ngăn lưu trữ dữ liệu trong bộ đệm vòng nhận (Circular Buffer) gồm $B$ phần tử. Cấu trúc này cho phép lưu trữ các chunk đến không đúng thứ tự (*out-of-order*) mà không làm tràn bộ nhớ.
- **Phần 2 - Ý nghĩa các trường:**
  - `data`: Mảng byte tĩnh 4096 byte chứa nội dung payload của chunk.
  - `len`: Số byte dữ liệu thực của chunk đó.
  - `seq`: Định danh số thứ tự chunk. Trường này mang tính sống còn để triệt tiêu lỗi **quấn vòng chỉ số (Index Wrap-Around)** khi bộ đệm $B$ ô được tái sử dụng tuần hoàn cho các chunk $k, k+B, k+2B,...$.
  - `present`: Trạng thái logic cho biết ô nhớ đang bận hay đang rảnh.
- **Phần 5 - An toàn bộ nhớ:** Mảng bộ đệm `chunk_slot_t *slots = calloc(B, sizeof(chunk_slot_t))` chiếm đúng $O(B)$ RAM và được khởi tạo toàn bộ bit 0, đảm bảo biến `present` ban đầu luôn bằng 0.

---

### 3.2. Hàm `sigchld_handler(int sig)`
```c
static void sigchld_handler(int sig)
{
    (void)sig;
    int saved_errno = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved_errno;
}
```
- **Phần 1 - Mục đích thiết kế:** Hàm xử lý tín hiệu bất đồng bộ (*Signal Handler*) được hệ điều hành kích hoạt khi bất kỳ tiến trình con nào (tạo bởi `fork()`) kết thúc, nhằm giải phóng bảng tiến trình và triệt tiêu hoàn toàn **tiến trình ma (Zombie/Defunct process)**.
- **Phần 2 - Tham số & Giá trị trả về:**
  - `int sig`: Mã tín hiệu (`SIGCHLD`).
  - Trả về: `void`.
- **Phần 3 - Cơ chế hoạt động:**
  - Bước 1: Lưu giá trị `errno` hiện tại vào biến cục bộ `saved_errno`.
  - Bước 2: Chạy vòng lặp `while (waitpid(-1, NULL, WNOHANG) > 0)`.
    - `-1`: Yêu cầu thu hồi trạng thái của bất kỳ tiến trình con nào đã kết thúc.
    - `NULL`: Không cần lưu mã trạng thái thoát.
    - `WNOHANG`: Cờ không chặn. Nếu không còn tiến trình con nào ở trạng thái chờ thu dọn, `waitpid()` trả về 0 hoặc lỗi `ECHILD` và kết thúc vòng lặp ngay, không làm treo tiến trình cha.
  - Bước 3: Khôi phục lại `errno = saved_errno`.
- **Phần 4 - Đoạn mã then chốt:** Vòng lặp `while` (thay vì `if`) là bắt buộc vì trong Linux, khi nhiều tiến trình con kết thúc cùng lúc, các tín hiệu `SIGCHLD` có thể bị hệ điều hành gộp lại thành một tín hiệu duy nhất.
- **Phần 5 - An toàn tín hiệu (Async-Signal-Safe):** Biến `errno` là biến toàn cục theo luồng. Việc lưu và khôi phục `errno` đảm bảo các hàm bị ngắt giữa chừng ở luồng chính không bị sai lệch mã lỗi.

---

### 3.3. Hàm `parse_int(const char *s, int *out)`
```c
static int parse_int(const char *s, int *out)
{
    if (!s || !*s) return 0;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') return 0;
    *out = (int)v;
    return 1;
}
```
- **Phần 1 - Mục đích thiết kế:** Chuyển đổi chuỗi ký tự thành số nguyên kiểu `int` an toàn tuyệt đối, thay thế toàn bộ hàm `atoi()` (vốn không có khả năng phát hiện lỗi nhập liệu, tràn số hoặc chuỗi chứa ký tự lạ).
- **Phần 2 - Tham số & Giá trị trả về:**
  - `const char *s`: Chuỗi ký tự đầu vào cần phân tích.
  - `int *out`: Con trỏ tới vùng nhớ nhận kết quả nếu hợp lệ.
  - Trả về: `1` nếu toàn bộ chuỗi là một số nguyên hợp lệ; `0` nếu chuỗi rỗng, chứa ký tự chữ/ký tự lạ hoặc vượt giới hạn kiểu dữ liệu.
- **Phần 3 - Cơ chế hoạt động:**
  - Kiểm tra điều kiện đầu vào con trỏ hợp lệ `!s || !*s`.
  - Xóa sạch `errno = 0`, gọi `strtol()` cơ số 10.
  - Kiểm tra `errno != 0` (bắt lỗi tràn số `ERANGE`).
  - Kiểm tra `end == s` (không có ký tự số nào được đọc).
  - Kiểm tra `*end != '\0'` (chuỗi có chứa ký tự rác bám theo sau, ví dụ `"5500abc"`).
- **Phần 4 - Đoạn mã then chốt:** `*end != '\0'` đảm bảo 100% độ sạch của chuỗi đầu vào.
- **Phần 5 - Xử lý ngoại lệ:** Bảo vệ chương trình trước các chuỗi đầu vào độc hại, xâu rỗng, hoặc các ký tự phân cách dòng lệnh không hợp lệ.

---

### 3.4. Hàm `is_alphanumeric_str(const char *str)`
```c
static int is_alphanumeric_str(const char *str)
{
    if (!str || !*str) return 0;
    for (int i = 0; str[i] != '\0'; i++) {
        if (!isalnum((unsigned char)str[i])) {
            return 0;
        }
    }
    return 1;
}
```
- **Phần 1 - Mục đích thiết kế:** Kiểm tra tính hợp lệ của chuỗi người dùng gửi lên trong Chế độ 1 theo đặc tả bài toán (chuỗi chỉ được chứa chữ cái `a-z`, `A-Z` và chữ số `0-9`).
- **Phần 2 - Tham số & Giá trị trả về:**
  - `const char *str`: Chuỗi ký tự cần kiểm tra.
  - Trả về: `1` nếu toàn bộ ký tự hợp lệ; `0` nếu chuỗi rỗng hoặc có chứa dấu cách, dấu chấm, ký tự xuống dòng, ký tự đặc biệt.
- **Phần 3 - Cơ chế hoạt động:** Duyệt từng ký tự từ đầu đến khi gặp ký tự kết thúc chuỗi `\0`. Ép kiểu ký tự sang `(unsigned char)` khi truyền vào hàm `isalnum()` để phòng ngừa lỗi hành vi không xác định (*Undefined Behavior*) khi gặp các ký tự có dấu âm (Extended ASCII).
- **Phần 5 - An toàn bộ nhớ:** Chặn hoàn toàn các chuỗi rỗng `!str || !*str`.

---

### 3.5. Hàm `serve_client(...)`
```c
static void serve_client(int sock, const char *cli_ip, int cli_port,
                         int buf_chunks, int drain_ms, int ack_loss)
```
- **Phần 1 - Mục đích thiết kế:** Vòng lặp điều phối chính của tiến trình con để phục vụ một Client duy nhất trong suốt thời gian kết nối TCP tồn tại.
- **Phần 2 - Tham số & Giá trị trả về:**
  - `int sock`: File descriptor của kết nối TCP với Client.
  - `cli_ip`, `cli_port`: Chuỗi địa chỉ IP và số cổng của Client để in log giám sát.
  - `buf_chunks`, `drain_ms`, `ack_loss`: Các tham số cấu hình bộ đệm nhận và giả lập môi trường mạng.
  - Trả về: `void`.
- **Phần 3 - Cơ chế hoạt động:**
  - Chạy vòng lặp vô hạn gọi `recv_frame(sock, &h, payload)`.
  - Nếu mã trả về là `RF_EOF` (client đóng kết nối bình thường) hoặc `RF_ERR` (đứt kết nối): Thoát vòng lặp để tiến trình con kết thúc và dọn dẹp.
  - Nếu gặp `RF_CRC` hoặc `RF_PROTO`: Bỏ qua khung tin lỗi, giữ vững con trỏ dòng byte.
  - **Xử lý Chế độ 1 (`h.type == T_STR`):**
    - Kiểm tra chuỗi qua `is_alphanumeric_str()`.
    - Nếu chứa ký tự không hợp lệ: In log cảnh báo, gửi khung `T_ERR` thông báo lỗi về Client.
    - Nếu hợp lệ: Băm MD5 in hoa, gọi `split_md5()` phân tách hai xâu ký tự chữ và số, in log chi tiết và gửi lần lượt 2 khung `T_LETTERS` và `T_DIGITS` về Client.
  - **Xử lý Chế độ 2 (`h.type == T_FBEGIN`):**
    - Chuyển giao quyền kiểm soát cho hàm chuyên trách `handle_file_transfer()`.
- **Phần 4 - Đoạn mã then chốt:** Luồng xử lý điều phối rành mạch, bảo đảm tính sẵn sàng phục vụ nhiều yêu cầu liên tiếp trong cùng một phiên kết nối TCP.

---

### 3.6. Hàm `handle_file_transfer(...)`
```c
static int handle_file_transfer(int sock, const char *cli_ip, int cli_port,
                                int buf_chunks, int drain_ms, int ack_loss,
                                const frame_hdr_t *init_h, const uint8_t *init_payload)
```
- **Phần 1 - Mục đích thiết kế:** Trung tâm tiếp nhận tệp lớn phía Server. Cài đặt toàn bộ mô hình máy trạng thái nhận tệp tin cậy bằng bộ đệm vòng ($O(B)$ RAM), cơ chế Cumulative ACK, điều khiển luồng chống tràn bộ đệm (Flow Control), ghi đĩa có độ trễ (`DrainMs`), tính băm MD5 theo dòng và xử lý ngắt đột ngột dọn dẹp file rác.
- **Phần 2 - Bảng tham số & Giá trị trả về:**
  - `sock`: Socket kết nối với Client.
  - `cli_ip`, `cli_port`: Thông tin định danh Client.
  - `buf_chunks`: Số ô nhớ của bộ đệm vòng ($B$).
  - `drain_ms`: Độ trễ mỗi lần ghi 1 chunk xuống đĩa (mô phỏng I/O chậm).
  - `ack_loss`: Tỷ lệ phần trăm giả lập mất gói xác nhận ACK.
  - `init_h`, `init_payload`: Khung tin `T_FBEGIN` ban đầu mang kích thước file và tên file.
  - Giá trị trả về: `0` nếu nhận tệp thành công trọn vẹn; `-1` nếu xảy ra lỗi nghiêm trọng (đứt kết nối, lỗi giao thức hoặc quá hạn 30 giây không có dữ liệu).

- **Phần 3 - Cơ chế hoạt động chi tiết qua 5 Pha (5 Phases):**

```mermaid
flowchart TD
    P1["Phase 1: Bắt tay & Khởi tạo<br/>Kiểm tra tên file, mở file đĩa, cấp phát O(B) slots, gửi initial ACK"] --> P2["Phase 2: Vòng lặp sự kiện poll()<br/>Tính toán poll_timeout giữa DrainMs và IDLE_MS (30s)"]
    P2 -->|Có dữ liệu mạng| P3["Phase 3: Tiếp nhận khung tin & Đẩy vào bộ đệm vòng<br/>Kiểm tra CRC32, lưu slot, tịnh tiến expected, gửi Cumulative ACK"]
    P2 -->|Đến hạn DrainMs| P4["Phase 4: Xả đĩa tuần tự & Mở lại cửa sổ<br/>write() chunk next_write, md5_update, gửi Window Update nếu wnd vừa mở từ 0"]
    P3 -->|Nhận T_FEND| P4
    P4 -->|Xả hết chunk & Nhận FEND| P5["Phase 5: Kết thúc & Kiểm tra toàn vẹn<br/>md5_final_hex, gửi T_FMD5, in nội dung nếu text <= 64KB, in bảng thống kê"]
```

#### Pha 1: Kiểm tra tính hợp lệ & Cấp phát tài nguyên ban đầu
- Trích xuất kích thước file bằng macro `get64(init_payload)`.
- Trích xuất tên tệp và thực hiện kiểm tra an ninh nghiêm ngặt: Độ dài tên $1 \le \text{len} \le 255$, cấm tuyệt đối các chuỗi `.` hoặc `..`, cấm các ký tự chuyển hướng thư mục `/` và `\`. Nếu vi phạm, gửi ngay khung `T_ERR` `"Error: Invalid file name"` và hủy bỏ.
- Gọi lệnh tạo thư mục an toàn `mkdir("received_files", 0755)`.
- Mở file đích theo mẫu `received_files/<IP>_<Port>_<Filename>` với cờ `O_WRONLY | O_CREAT | O_TRUNC`.
- Cấp phát bộ đệm vòng: `slots = calloc(buf_chunks, sizeof(chunk_slot_t))` chiếm đúng $O(B)$ RAM.
- Gửi khung ACK ban đầu: `T_ACK(seq = 0, wnd = buf_chunks)`. Khung này miễn nhiễm với giả lập `AckLoss%` để bảo đảm Client bắt đầu truyền tin cậy.

#### Pha 2: Vòng lặp sự kiện `poll()` đa kênh không chặn
- Sử dụng hàm `poll()` trên socket với thời gian chờ tính toán linh hoạt:
  - Nếu còn chunk trong bộ đệm chưa kịp ghi đĩa (`next_write < expected`): Chờ đúng khoảng thời gian còn lại đến hạn ghi đĩa `next_drain_time - now`.
  - Nếu toàn bộ chunk đã được ghi đĩa (`next_write == expected`): Chờ dữ liệu mới từ Client với thời hạn tối đa 30 giây (`IDLE_MS = 30000 ms`). Nếu quá 30 giây không có hoạt động, Server in log timeout, đóng file, gọi `unlink()` xóa file dở dang và giải phóng tài nguyên.

#### Pha 3: Xử lý dữ liệu mạng & Cơ chế Bộ đệm vòng
- Đọc khung tin từ socket qua `recv_frame()`:
  - Nếu gặp `RF_EOF` hoặc `RF_ERR`: Client bị ngắt đột ngột $\rightarrow$ đóng file, gọi `unlink(target_path)`, in log `Partial file removed.` và thoát.
  - Nếu gặp `RF_CRC`: Khung tin bị hỏng trong quá trình truyền $\rightarrow$ tăng biến `bad_crc++`, **âm thầm loại bỏ, không gửi ACK**.
  - Nếu nhận khung `T_DATA(s)`:
    - Nếu $s < \text{expected}$: Đây là chunk cũ truyền lại do ACK trước bị mất $\rightarrow$ tăng `dups++`.
    - Nếu $s \ge \text{next\_write} + B$: Chunk vượt ra ngoài ranh giới cửa sổ nhận $\rightarrow$ tăng `outside_window++` (không bao giờ xảy ra nếu Client chuẩn).
    - Nếu $\text{expected} \le s < \text{next\_write} + B$: Chunk nằm trong cửa sổ nhận:
      - Nếu $s > \text{expected}$: Tăng `out_of_order++`.
      - Lưu payload vào ô `slots[s % B]`, lưu độ dài, gán `slot->seq = s`, `slot->present = 1`.
      - Tịnh tiến biến `expected`: Duyệt liên tiếp chừng nào ô `expected % B` có `present == 1` và `seq == expected` thì tăng `expected++`.
      - Tính toán kích thước cửa sổ nhận còn lại: $\text{wnd} = \text{next\_write} + B - \text{expected}$.
      - Gửi khung `T_ACK(seq = expected, wnd = wnd)` về Client (có áp dụng xác suất `AckLoss%`).
  - Nếu nhận khung `T_PROBE`: Phản hồi ngay lập tức một khung `T_ACK` chứa kích thước cửa sổ nhận và chỉ số `expected` hiện tại.
  - Nếu nhận khung `T_FEND`: Đánh dấu cờ `fend_received = 1`, lập tức xả toàn bộ các chunk còn lại trong bộ đệm xuống đĩa (bỏ qua `DrainMs`) rồi thoát vòng lặp.

#### Pha 4: Xả dữ liệu xuống đĩa tuần tự & Mở lại cửa sổ nhận
- Khi đến hạn `DrainMs` (`now >= next_drain_time`) và còn chunk chưa ghi (`next_write < expected`):
  - Lấy ô `slot = &slots[next_write % B]`.
  - Ghi dữ liệu xuống file đĩa bằng `write(fd, slot->data, slot->len)`.
  - Quét từng byte của chunk để kiểm tra xem tệp có chứa byte `\0` (nhị phân) hay không để thiết lập cờ `is_text`.
  - Cập nhật dòng băm MD5: `md5_update(md5_ctx, slot->data, slot->len)`.
  - Đánh dấu giải phóng ô nhớ: `slot->present = 0`.
  - Lưu lại giá trị cửa sổ cũ `old_wnd`, tăng con trỏ `next_write++`, tính cửa sổ mới `new_wnd`.
  - **Kỹ thuật Window Update:** Nếu trước đó cửa sổ nhận bị đóng bằng 0 (`old_wnd == 0`) và nay có ô trống vừa được giải phóng (`new_wnd > 0`), Server gửi ngay một khung `T_ACK(seq = expected, wnd = new_wnd)` đến Client để giải phóng tình trạng chờ của Client.

#### Pha 5: Kết thúc truyền tin & Kiểm tra toàn vẹn
- Đóng file descriptor `close(fd)`.
- Kết xuất chuỗi băm MD5 cuối cùng bằng `md5_final_hex()`.
- Gửi khung `T_FMD5` chứa chuỗi mã băm 32 ký tự hex về cho Client đối chiếu.
- Nếu tệp tải lên là file văn bản thuần túy (`is_text == 1`) và có kích thước $\le 64\text{ KB}$, in toàn bộ nội dung file ra màn hình console của Server.
- In bảng thống kê chi tiết hiệu năng truyền tải và giải phóng bộ đệm `free(slots)`.

- **Phần 4 - Trích đoạn mã then chốt:**
```c
/* Tịnh tiến expected an toàn chống quấn vòng */
while (expected < total_chunks &&
       expected < next_write + B &&
       slots[expected % B].present &&
       slots[expected % B].seq == expected) {
    expected++;
}

/* Kỹ thuật gửi ACK mở lại cửa sổ khi old_wnd == 0 */
uint16_t old_wnd = (uint16_t)(next_write + B - expected);
next_write++;
uint16_t new_wnd = (uint16_t)(next_write + B - expected);
if (old_wnd == 0 && new_wnd > 0) {
    send_frame(sock, T_ACK, new_wnd, expected, NULL, 0);
}
```

- **Phần 5 - Xử lý ngoại lệ & An toàn tài nguyên:**
  - **Dọn dẹp file rác:** Bất kỳ tình huống bất thường nào (đứt kết nối mạng giữa chừng, quá hạn 30 giây không nhận được gói tin, lỗi hệ thống) đều kích hoạt đoạn mã đóng file, gọi `unlink(target_path)` để xóa sạch tệp tin dở dang, giải phóng bộ nhớ `slots` và ngữ cảnh MD5.
  - **Chống lỗi quấn vòng (Wrap-Around):** Bắt buộc so khớp `slot->seq == expected` để tránh nhận nhầm chunk của chu kỳ vòng trước chưa bị ghi đè.

---

### 3.7. Hàm `main(...)` của Server
```c
int main(int argc, char *argv[])
```
- **Phần 1 - Mục đích thiết kế:** Điểm khởi đầu của chương trình Server, chịu trách nhiệm phân tích đối số dòng lệnh, khởi tạo socket lắng nghe và thiết lập mô hình phục vụ đồng thời đa tiến trình (*Concurrent Forking Architecture*).
- **Phần 2 - Tham số & Giá trị trả về:**
  - `argc`, `argv`: Cú pháp dòng lệnh: `./server PortNumber [BufferChunks] [DrainMs] [AckLoss%]`.
  - Trả về: `0` khi hoàn thành, `1` nếu tham số không hợp lệ hoặc khởi tạo socket thất bại.
- **Phần 3 - Cơ chế hoạt động:**
  - Kiểm tra số lượng và tính hợp lệ của các tham số bằng hàm `parse_int()`:
    - `PortNumber`: $1 \le \text{port} \le 65535$.
    - `BufferChunks`: Mặc định 64, giới hạn $1 \le B \le 4096$.
    - `DrainMs`: Mặc định 0, giới hạn $0 \le \text{delay} \le 10000$ ms.
    - `AckLoss%`: Mặc định 0, giới hạn $0 \le \text{loss} \le 90\%$.
  - Đăng ký hàm xử lý tín hiệu `sigchld_handler` qua `sigaction()` với cờ `SA_RESTART | SA_NOCLDSTOP`.
  - Tạo socket TCP `listen_sock = socket(AF_INET, SOCK_STREAM, 0)`.
  - Thiết lập cờ `SO_REUSEADDR` qua `setsockopt()` để socket có thể gán lại cổng ngay lập tức sau khi tắt server mà không bị lỗi `Address already in use` do trạng thái `TIME_WAIT`.
  - Gọi `bind()` và `listen(listen_sock, 10)`.
  - Chạy vòng lặp vô hạn `while (1)` gọi `accept()`:
    - Khi có Client kết nối, gọi `fork()` tách làm hai tiến trình:
      - **Tiến trình con (`pid == 0`):** Đóng `listen_sock`, khởi tạo seed ngẫu nhiên độc lập `srand(time(NULL) ^ getpid())`, kích hoạt cờ `TCP_NODELAY`, gọi `serve_client()`, đóng kết nối và thoát `exit(0)`.
      - **Tiến trình cha (`pid > 0`):** Đóng ngay `conn_sock` và lập tức quay lại đón Client tiếp theo.
- **Phần 5 - An toàn bộ nhớ & Tài nguyên:** Việc đóng đúng các descriptor không dùng (`listen_sock` ở con, `conn_sock` ở cha) là quy tắc bắt buộc trong Unix Network Programming để tránh rò rỉ socket và cạn kiệt tài nguyên hệ điều hành.

---

### 3.8. Trực quan hóa cơ chế Bộ đệm vòng (Circular Buffer)

Giả sử bộ đệm vòng nhận có kích thước $B = 4$ ô nhớ. Công thức quản lý:
- `next_write`: Chỉ số chunk nhỏ nhất chưa được ghi xuống đĩa.
- `expected`: Chỉ số chunk nhỏ nhất chưa nhận được (tất cả chunk $< \text{expected}$ đã nhận đủ).
- Điều kiện tiếp nhận chunk $s$: $\text{expected} \le s < \text{next\_write} + B$.
- Kích thước cửa sổ công bố: $\text{wnd} = \text{next\_write} + B - \text{expected}$.

```text
========================================================================================
TRẠNG THÁI 1: Ban đầu (Chưa nhận chunk nào)
next_write = 0, expected = 0 => wnd = 0 + 4 - 0 = 4 ô trống
+------------------+------------------+------------------+------------------+
|      Slot 0      |      Slot 1      |      Slot 2      |      Slot 3      |
|     [ TRỐNG ]    |     [ TRỐNG ]    |     [ TRỐNG ]    |     [ TRỐNG ]    |
+------------------+------------------+------------------+------------------+
          ^
          |-- next_write = 0 (chunk kế tiếp cần ghi)
          |-- expected = 0   (chunk kế tiếp cần nhận)
Server gửi ACK(seq = 0, wnd = 4)
========================================================================================

TRẠNG THÁI 2: Nhận DATA 0 (Đúng thứ tự)
- DATA 0 lưu vào slot (0 % 4) = Slot 0. Đánh dấu present = 1, seq = 0.
- expected tịnh tiến lên 1. next_write vẫn = 0 (chưa kịp ghi đĩa).
- wnd = 0 + 4 - 1 = 3 ô trống.
+------------------+------------------+------------------+------------------+
|      Slot 0      |      Slot 1      |      Slot 2      |      Slot 3      |
|    [ CHUNK 0 ]   |     [ TRỐNG ]    |     [ TRỐNG ]    |     [ TRỐNG ]    |
+------------------+------------------+------------------+------------------+
          ^                  ^
          |                  |-- expected = 1
          |-- next_write = 0
Server gửi ACK(seq = 1, wnd = 3)
========================================================================================

TRẠNG THÁI 3: DATA 1 bị mất trên mạng! DATA 2 và DATA 3 đến (Sai thứ tự / Out-of-order)
- DATA 2 lưu vào slot (2 % 4) = Slot 2. Đánh dấu present = 1, seq = 2.
- DATA 3 lưu vào slot (3 % 4) = Slot 3. Đánh dấu present = 1, seq = 3.
- expected VẪN LÀ 1 (vì đang thiếu Chunk 1). Server không thể nhảy expected lên 4!
- wnd = 0 + 4 - 1 = 3 ô trống.
+------------------+------------------+------------------+------------------+
|      Slot 0      |      Slot 1      |      Slot 2      |      Slot 3      |
|    [ CHUNK 0 ]   |     [ TRỐNG ]    |    [ CHUNK 2 ]   |    [ CHUNK 3 ]   |
+------------------+------------------+------------------+------------------+
          ^                  ^
          |                  |-- expected = 1 (Đang chờ Chunk 1 lấp lỗ hổng!)
          |-- next_write = 0
Server gửi ACK(seq = 1, wnd = 3) hai lần liên tiếp (ACK trùng lặp lần 1 & 2)
========================================================================================

TRẠNG THÁI 4: Client Fast Retransmit gửi lại DATA 1 đến nơi (Lấp lỗ hổng!)
- DATA 1 lưu vào slot (1 % 4) = Slot 1. Đánh dấu present = 1, seq = 1.
- expected kiểm tra liên tiếp: Slot 1 có Chunk 1, Slot 2 có Chunk 2, Slot 3 có Chunk 3!
- expected NHẢY VỌT từ 1 lên 4!
- wnd = 0 + 4 - 4 = 0 (Bộ đệm đã đầy 100% - CỬA SỔ BẰNG 0 / ZERO WINDOW!)
+------------------+------------------+------------------+------------------+
|      Slot 0      |      Slot 1      |      Slot 2      |      Slot 3      |
|    [ CHUNK 0 ]   |    [ CHUNK 1 ]   |    [ CHUNK 2 ]   |    [ CHUNK 3 ]   |
+------------------+------------------+------------------+------------------+
          ^                                                                     ^
          |                                                                     |-- expected = 4
          |-- next_write = 0
Server gửi ACK(seq = 4, wnd = 0) => Client nhận được wnd = 0 sẽ dừng gửi ngay!
========================================================================================

TRẠNG THÁI 5: Server ghi xong Chunk 0 xuống đĩa (Giải phóng Slot 0)
- Chunk 0 được ghi đĩa và md5_update. Slot 0 đặt lại present = 0 (trống).
- next_write tăng lên 1.
- wnd = 1 + 4 - 4 = 1 (Cửa sổ nhận vừa được mở lại 1 ô!).
+------------------+------------------+------------------+------------------+
|      Slot 0      |      Slot 1      |      Slot 2      |      Slot 3      |
|     [ TRỐNG ]    |    [ CHUNK 1 ]   |    [ CHUNK 2 ]   |    [ CHUNK 3 ]   |
+------------------+------------------+------------------+------------------+
                             ^                                                  ^
                             |                                                  |-- expected = 4
                             |-- next_write = 1
Server phát hiện old_wnd == 0 && new_wnd > 0 => Gửi ngay ACK(seq = 4, wnd = 1) mở cửa sổ!
Client nhận được ACK này sẽ tiếp tục gửi Chunk 4 vào Slot (4 % 4) = Slot 0!
========================================================================================
```

---

## 4. Giải thích chi tiết các hàm trong Client (`client.c`)

### 4.1. Hàm `parse_int(const char *s, int *out)`
- **Phần 1 - Mục đích thiết kế:** Kiểm tra và chuyển đổi an toàn các tham số dòng lệnh đầu vào của Client (`PortNumber`, `Loss%`, `Corrupt%`).
- **Phần 2 - Tham số & Giá trị trả về:** Nhận chuỗi `s`, trả về `1` và ghi giá trị vào `*out` nếu là số nguyên hợp lệ, ngược lại trả về `0`.
- **Phần 3 - Cơ chế hoạt động:** Hoàn toàn tương tự phiên bản bên Server, sử dụng `strtol()` kết hợp kiểm tra con trỏ kết thúc `*end == '\0'` và cờ lỗi `errno`.

---

### 4.2. Hàm `trim_crlf(char *str)`
```c
static void trim_crlf(char *str)
{
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}
```
- **Phần 1 - Mục đích thiết kế:** Loại bỏ triệt để các ký tự xuống dòng (`\n`) hoặc ký tự về đầu dòng của chuẩn Windows (`\r`) bám ở cuối xâu do hàm `fgets()` đọc vào từ bàn phím.
- **Phần 2 - Tham số & Giá trị trả về:**
  - `char *str`: Chuỗi ký tự cần cắt tỉa (thay đổi trực tiếp trên bộ nhớ xâu).
  - Trả về: `void`.
- **Phần 3 - Cơ chế hoạt động:** Lấy độ dài chuỗi bằng `strlen()`. Duyệt ngược từ cuối chuỗi về trước, hễ gặp byte `\r` hoặc `\n` thì ghi đè ký tự kết thúc chuỗi `\0` và giảm dần độ dài. Dừng lại ngay khi gặp ký tự thông thường đầu tiên từ đuôi.
- **Phần 5 - An toàn bộ nhớ:** Kiểm tra con trỏ `!str` ngăn ngừa truy cập con trỏ NULL.

---

### 4.3. Hàm `extract_basename(const char *filepath)`
```c
static const char *extract_basename(const char *filepath)
{
    if (!filepath) return "";
    const char *slash = strrchr(filepath, '/');
    const char *backslash = strrchr(filepath, '\\');
    const char *base = filepath;
    if (slash && slash >= base) base = slash + 1;
    if (backslash && backslash >= base) base = backslash + 1;
    return base;
}
```
- **Phần 1 - Mục đích thiết kế:** Tách lấy tên tệp ngắn gọn (*Filename*) từ một đường dẫn đầy đủ (*Full Path*) để gửi trong thông điệp bắt tay `T_FBEGIN`, hỗ trợ cả chuẩn phân cách thư mục của Linux/Unix (`/`) và Windows (`\`).
- **Phần 2 - Tham số & Giá trị trả về:**
  - `const char *filepath`: Chuỗi đường dẫn tệp tin (ví dụ `/home/user/data/test.bin` hoặc `C:\data\file.txt`).
  - Trả về: Con trỏ chỉ tới ký tự đầu tiên của tên tệp (ví dụ `test.bin` hoặc `file.txt`).
- **Phần 3 - Cơ chế hoạt động:** Sử dụng hàm `strrchr()` để tìm kiếm vị trí xuất hiện cuối cùng của ký tự `/` và `\`. So sánh và lấy vị trí sau cùng nhất cộng thêm 1 byte để trỏ tới tên file thực sự. Không thực hiện cấp phát bộ nhớ động (`malloc`).
- **Phần 5 - An toàn bộ nhớ:** Hàm trả về con trỏ nằm trực tiếp trong chuỗi gốc, đạt hiệu năng $O(1)$ RAM và không sinh rò rỉ bộ nhớ.

---

### 4.4. Hàm `send_chunk(...)`
```c
static void send_chunk(int sock, int fd, uint32_t chunk_idx, uint64_t file_size,
                       int loss_pct, int corrupt_pct,
                       uint64_t *transmissions, uint64_t *faults_dropped, uint64_t *faults_corrupted)
```
- **Phần 1 - Mục đích thiết kế:** Đọc chính xác một khối dữ liệu từ tệp trên đĩa, đóng gói thành khung tin `T_DATA`, thực thi cơ chế mô phỏng lỗi đường truyền (`Loss%`, `Corrupt%`), và truyền qua socket TCP.
- **Phần 2 - Bảng tham số:**
  - `sock`: Socket kết nối tới Server.
  - `fd`: File descriptor của tệp nguồn đang mở phía Client.
  - `chunk_idx`: Chỉ số thứ tự tuần tự của chunk ($0, 1, 2, ...$).
  - `file_size`: Kích thước toàn thể của tệp để tính toán kích thước chunk cuối cùng.
  - `loss_pct`, `corrupt_pct`: Tỷ lệ phần trăm giả lập mất gói và làm sai lệch byte dữ liệu.
  - `transmissions`, `faults_dropped`, `faults_corrupted`: Các con trỏ cập nhật biến thống kê toàn cục.
- **Phần 3 - Cơ chế hoạt động chi tiết:**
  - Bước 1: Tăng số lần thử truyền `(*transmissions)++`.
  - Bước 2: Kiểm tra xác suất mất gói `chance(loss_pct)`. Nếu trúng: Tăng `(*faults_dropped)++` và **thoát hàm ngay lập tức**, không gọi lệnh gửi qua socket (mô phỏng gói tin bị rớt trên router).
  - Bước 3: Tính toán vị trí đọc trong file `offset = (off_t)chunk_idx * CHUNK_SIZE`.
  - Bước 4: Tính toán độ dài chunk. Nếu là chunk cuối cùng thì `chunk_len = file_size - offset`, ngược lại là đúng 4096 byte.
  - Bước 5: Gọi hàm `pread(fd, payload, chunk_len, offset)` để đọc trực tiếp dữ liệu từ đĩa vào mảng stack. Lệnh `pread` không làm thay đổi con trỏ đọc của file descriptor `fd`, bảo đảm an toàn đa luồng/đa tiến trình.
  - Bước 6: Đóng khung chuẩn qua `build_frame(frame_buf, T_DATA, 0, chunk_idx, payload, chunk_len)`. Tại bước này, mã băm `CRC32` được tính trên dữ liệu gốc hoàn toàn chính xác.
  - Bước 7: Kiểm tra xác suất làm hỏng dữ liệu `chance(corrupt_pct)`. Nếu trúng và chunk có dữ liệu: Tăng `(*faults_corrupted)++`, thực hiện đảo bit byte payload đầu tiên: `frame_buf[HDR_LEN] ^= 0xFF`.
  - Bước 8: Gửi toàn bộ khung tin ra socket qua `send_all()`.
- **Phần 4 - Đoạn mã then chốt:**
```c
/* Đảo bit sau khi tính CRC32 để mô phỏng suy hao đường truyền */
if (chance(corrupt_pct) && chunk_len > 0) {
    (*faults_corrupted)++;
    frame_buf[HDR_LEN] ^= 0xFF; /* Header chiếm 16 byte, byte 16 là payload */
}
send_all(sock, frame_buf, total_len);
```
- **Phần 5 - Ý nghĩa kỹ thuật cốt lõi:** Việc đảo bit **bắt buộc phải thực hiện sau hàm `build_frame()`**. Nếu đảo bit trước khi gọi `build_frame()`, CRC32 sẽ được tính trên dữ liệu đã hỏng $\rightarrow$ Server nhận được sẽ thấy CRC khớp và chấp nhận dữ liệu sai, vi phạm kiểm thử lỗi.

---

### 4.5. Hàm `handle_mode_1(int sock)`
```c
static void handle_mode_1(int sock)
```
- **Phần 1 - Mục đích thiết kế:** Cài đặt luồng tương tác của Chế độ 1 (`Send any string`): Nhập chuỗi ký tự, đóng gói khung `T_STR`, gửi lên Server và nhận kết quả phân tách chữ/số hoặc thông báo lỗi.
- **Phần 2 - Tham số:** `int sock`: Socket kết nối với Server.
- **Phần 3 - Cơ chế hoạt động:**
  - Vòng lặp cho phép người dùng nhập liên tục các chuỗi.
  - Nếu người dùng nhấn Enter với chuỗi rỗng $\rightarrow$ quay lại Menu chính.
  - Kiểm tra giới hạn độ dài chuỗi $\le 1024$ ký tự (`MAX_STR`). Nếu vượt quá $\rightarrow$ báo lỗi `Error: String too long (max 1024 characters)`.
  - Gửi khung `T_STR` qua `send_frame()`.
  - Đọc khung phản hồi đầu tiên:
    - Nếu nhận khung `T_ERR`: In nội dung lỗi Server trả về.
    - Nếu nhận khung `T_LETTERS`: Đọc tiếp khung thứ hai `T_DIGITS`.
    - Tự tính MD5 và phân tách chữ/số cục bộ trên Client bằng `split_md5()` để đối chiếu chéo với kết quả của Server. Nếu trùng khớp tuyệt đối, in thông báo `Check: Match`.

---

### 4.6. Hàm `handle_mode_2(...)`
```c
static void handle_mode_2(int sock, int loss_pct, int corrupt_pct)
```
- **Phần 1 - Mục đích thiết kế:** Trái tim điều khiển toàn bộ quá trình truyền tệp phía Client. Cài đặt thuật toán **Cửa sổ trượt (Sliding Window)** đầy đủ các tính năng: Bơm dữ liệu không chặn, quản lý thời gian quá hạn truyền lại (`RTO Timer`), cơ chế nhân đôi thời gian chờ (`Exponential Backoff`), phục hồi tức thì bằng `Fast Retransmit` (3 Dup ACKs), cơ chế thăm dò `Zero-Window Probing`, và kiểm định tính toàn vẹn tệp bằng mã băm MD5.
- **Phần 2 - Tham số:**
  - `sock`: Socket kết nối Server.
  - `loss_pct`, `corrupt_pct`: Tỷ lệ lỗi giả lập trên đường truyền.

- **Phần 3 - Cơ chế hoạt động chi tiết qua 5 Pha (5 Phases):**

```mermaid
flowchart TD
    CP1["Phase 1: Bắt tay & Tính MD5 trước<br/>Kiểm tra file, md5_fd_hex O(1) RAM, gửi T_FBEGIN, nhận initial ACK"] --> CP2["Phase 2: Bơm dữ liệu theo Cửa sổ trượt<br/>Gửi chunk next chừng nào next < edge && next < base + 256"]
    CP2 --> CP3["Phase 3: Chờ sự kiện poll()<br/>Timeout = min(RTO deadline, Persist deadline)"]
    CP3 -->|Nhận ACK mới seq > base| CP4A["ACK tiến: base = seq, reset RTO = 200ms, gia hạn timer"]
    CP3 -->|Nhận 3 ACK trùng seq == base| CP4B["Fast Retransmit: Gửi lại ngay chunk base, reset RTO = 200ms"]
    CP3 -->|RTO Timer hết hạn| CP4C["Timeout Retransmit: Gửi lại chunk base, RTO = min(RTO*2, 3000ms)"]
    CP3 -->|Persist Timer hết hạn| CP4D["Zero-Window Probe: Gửi khung T_PROBE lên Server"]
    CP4A -->|base < total_chunks| CP2
    CP4B --> CP3
    CP4C --> CP3
    CP4D --> CP3
    CP4A -->|base == total_chunks| CP5["Phase 5: Kết thúc & So khớp MD5<br/>Gửi T_FEND, nhận T_FMD5, so khớp local_md5, in bảng thống kê"]
```

#### Pha 1: Chuẩn bị tệp tin & Bắt tay ban đầu
- Nhập đường dẫn tệp tin từ bàn phím, kiểm tra sự tồn tại bằng `stat()` và đảm bảo là tệp thông thường `S_ISREG()`.
- Trích xuất tên tệp rút gọn qua `extract_basename()`.
- Tính toán trước mã băm MD5 toàn bộ file bằng hàm `md5_fd_hex(fd, local_md5)`. Hàm này đọc tuần tự từng khối 64KB rồi cập nhật, giữ mức tiêu thụ RAM luôn là $O(1)$.
- Tính tổng số lượng chunk: $\text{total\_chunks} = \lceil \text{file\_size} / 4096 \rceil$.
- Gửi khung tin bắt tay `T_FBEGIN` chứa 8 byte kích thước file (`put64`) ghép với chuỗi tên file.
- Sử dụng hàm `poll()` chờ tối đa 5 giây để nhận khung `T_ACK` đầu tiên từ Server. Từ khung này, Client xác định được kích thước bộ đệm nhận ban đầu của Server và thiết lập ranh giới cửa sổ trượt: `edge = h.seq + h.wnd`.

#### Pha 2: Quản lý các biến trạng thái Cửa sổ trượt
Các biến cốt lõi điều khiển luồng:
- `base`: Chỉ số chunk nhỏ nhất đã gửi nhưng chưa được xác nhận bởi Server.
- `next`: Chỉ số chunk tiếp theo sẵn sàng để gửi.
- `edge`: Ranh giới trên cùng của cửa sổ nhận mà Server cho phép gửi tới (`edge = ack.seq + ack.wnd`).
- `MAX_INFLIGHT = 256`: Giới hạn an toàn số lượng chunk tối đa được phép đang bay trên mạng mà chưa có ACK.

#### Pha 3: Bơm dữ liệu & Vòng lặp sự kiện `poll()`
- Vòng lặp truyền tin: `while (base < total_chunks)`:
  - **1. Bơm chunk mới:** Chừng nào `next < total_chunks && next < edge && next < base + MAX_INFLIGHT`:
    - Gọi `send_chunk()` gửi chunk `next`.
    - Nếu bộ hẹn giờ RTO chưa chạy: Khởi động bộ hẹn giờ cho chunk `base` (`timer_running = 1`, `timer_deadline = now_ms() + rto_ms`).
    - Tăng `next++`.
  - **2. Kiểm tra trạng thái Zero-Window:** Nếu `base < total_chunks && edge <= base`: Cửa sổ nhận của Server đã đóng hoàn toàn bằng 0. Nếu bộ hẹn giờ thăm dò chưa bật, thiết lập `persist_deadline = now_ms() + 200 ms`.
  - **3. Tính toán `poll_timeout`:** Lấy khoảng thời gian ngắn nhất giữa hạn chót của RTO Timer (`timer_deadline`) và hạn chót của Persist Timer (`persist_deadline`).
  - **4. Gọi hàm `poll(&pfd, 1, poll_timeout)`:** Chờ dữ liệu phản hồi từ socket hoặc thức dậy khi một trong các bộ hẹn giờ hết hạn.

#### Pha 4: Xử lý các biến cố mạng (ACK, Timeout, Fast Retransmit, Zero-Window)
- **Biến cố 1: Nhận được khung `T_ACK` từ socket:**
  - Nếu `ack.seq > base` (ACK tiến bộ):
    - Cập nhật `base = ack.seq`.
    - Cập nhật ranh giới cửa sổ: `edge = ack.seq + ack.wnd`.
    - Đặt lại số đếm ACK trùng lặp: `dup_ack_count = 0`.
    - Đặt lại thời gian timeout về giá trị ban đầu: `rto_ms = RTO_INIT_MS (200 ms)`.
    - Nếu vẫn còn chunk đang bay (`base < next`): Gia hạn lại bộ hẹn giờ cho `base` mới (`timer_deadline = now_ms() + rto_ms`).
    - Nếu toàn bộ chunk đã được xác nhận (`base == next`): Tắt bộ hẹn giờ RTO (`timer_running = 0`).
    - Nếu cửa sổ nhận mở (`ack.wnd > 0`): Hủy bộ hẹn giờ Persist Timer (`persist_deadline = 0`).
  - Nếu `ack.seq == base` (ACK trùng lặp - Duplicate ACK):
    - Cập nhật lại ranh giới cửa sổ: `edge = ack.seq + ack.wnd`.
    - Tăng biến đếm `dup_ack_count++`.
    - **Cơ chế Fast Retransmit:** Khi `dup_ack_count == 3`: Client kết luận gói `base` đã bị mất trên đường truyền $\rightarrow$ Tăng biến `retx_fast++`, gọi ngay `send_chunk(base)` để gửi lại chunk `base` lập tức mà không cần chờ RTO timeout. Khôi phục `rto_ms = 200 ms` và gia hạn lại bộ hẹn giờ.
- **Biến cố 2: Hết hạn bộ hẹn giờ RTO (`now >= timer_deadline`):**
  - Tăng biến đếm `retx_timeout++`.
  - Gọi `send_chunk(base)` để truyền lại chunk bị tắc nghẽn.
  - **Cơ chế Exponential Backoff:** Nhân đôi thời gian chờ: `rto_ms = min(rto_ms * 2, 3000 ms)`.
  - Gia hạn lại `timer_deadline = now_ms() + rto_ms`.
- **Biến cố 3: Hết hạn Persist Timer (`persist_deadline > 0 && now >= persist_deadline`):**
  - Tăng biến đếm `zero_window_probes++`.
  - Gửi khung thăm dò rỗng `T_PROBE` lên Server để kích thích Server gửi lại kích thước cửa sổ nhận mới nhất.
  - Đặt lại hạn thăm dò tiếp theo sau 200 ms: `persist_deadline = now_ms() + 200 ms`.

#### Pha 5: Kết thúc truyền tệp & Đối chiếu mã băm MD5
- Khi `base == total_chunks`, toàn bộ các chunk đã được Server xác nhận thành công.
- Client gửi khung kết thúc `T_FEND` mang tổng số chunk trong trường `seq`.
- Chờ trong 5 giây để nhận khung `T_FMD5` từ Server.
- So sánh chuỗi MD5 của Server với chuỗi `local_md5` tính toán ban đầu bằng hàm `strcasecmp()`. Nếu khớp hoàn toàn, in `Check: Match`.
- Tính toán thời gian truyền thực tế (`Elapsed`), thông lượng trung bình (`Throughput MB/s`), và in bảng thống kê chi tiết toàn bộ các chỉ số kiểm thử.

- **Phần 4 - Trích đoạn mã then chốt:**
```c
/* Bơm dữ liệu tôn trọng cả cửa sổ Server lẫn giới hạn MAX_INFLIGHT */
while (next < total_chunks && next < edge && next < base + MAX_INFLIGHT) {
    send_chunk(sock, fd, next, file_size, loss_pct, corrupt_pct,
               &transmissions, &faults_dropped, &faults_corrupted);
    if (!timer_running) {
        timer_running = 1;
        timer_deadline = now_ms() + rto_ms;
    }
    next++;
}

/* Fast Retransmit khi nhận đủ 3 ACK trùng lặp */
if (ack_h.seq == base) {
    dup_ack_count++;
    if (dup_ack_count == 3) {
        retx_fast++;
        send_chunk(sock, fd, base, file_size, loss_pct, corrupt_pct,
                   &transmissions, &faults_dropped, &faults_corrupted);
        rto_ms = RTO_INIT_MS;
        timer_deadline = now_ms() + rto_ms;
        timer_running = 1;
    }
}
```

- **Phần 5 - An toàn bộ nhớ:** Client luôn đóng file descriptor `close(fd)` trước khi thoát hàm, tuyệt đối không giữ tài nguyên mở khi gặp sự cố mạng.

---

### 4.7. Hàm `main(...)` của Client
```c
int main(int argc, char *argv[])
```
- **Phần 1 - Mục đích thiết kế:** Điểm nhập của chương trình Client, phân tích đối số dòng lệnh, thiết lập kết nối socket TCP tới Server và chạy vòng lặp giao diện dòng lệnh (Menu).
- **Phần 2 - Tham số & Giá trị trả về:**
  - Cú pháp: `./client IPAddress PortNumber [Loss%] [Corrupt%]`.
  - Trả về: `0` khi người dùng chọn thoát hoặc gặp EOF, `1` nếu tham số sai hoặc kết nối mạng thất bại.
- **Phần 3 - Cơ chế hoạt động:**
  - Kiểm tra địa chỉ IP bằng `inet_pton(AF_INET, argv[1], &server_ip)`.
  - Phân tích `PortNumber` (1 - 65535), `Loss%` (0 - 90%), `Corrupt%` (0 - 90%) bằng `parse_int()`.
  - Tạo socket TCP, khởi tạo hạt giống ngẫu nhiên `srand(time(NULL) ^ getpid())`.
  - Kích hoạt cờ `TCP_NODELAY` qua `setsockopt()`.
  - Gọi `connect()` tới Server.
  - Vòng lặp Menu tương tác:
    - Nhập `1` $\rightarrow$ gọi `handle_mode_1(sock)`.
    - Nhập `2` $\rightarrow$ gọi `handle_mode_2(sock, loss_pct, corrupt_pct)`.
    - Nhập `3` hoặc gặp tín hiệu `EOF` (khi nhấn Ctrl+D hoặc chuyển hướng tệp) $\rightarrow$ In thông điệp `"Connection closed. Goodbye!"`, đóng socket và thoát chương trình an toàn với mã 0.
- **Phần 5 - An toàn tín hiệu:** Kích hoạt `TCP_NODELAY` giúp các gói tin điều khiển nhỏ (`T_ACK`, `T_PROBE`) được đẩy tức thì ra cáp mạng, loại bỏ độ trễ gom gói của thuật toán Nagle.

---

### 4.8. Vết chạy từng bước Cửa sổ trượt & Fast Retransmit

Giả định: Cửa sổ nhận $B = 4$. Client gửi tệp gồm 5 Chunk ($0, 1, 2, 3, 4$). Chunk 1 bị giả lập mất gói (`Loss%`).

```mermaid
sequenceDiagram
    autonumber
    actor C as Client
    actor S as Server

    Note over C,S: Bước 1: Bắt tay khởi tạo
    C->>S: T_FBEGIN [size, filename]
    S-->>C: T_ACK [seq=0, wnd=4] (base=0, edge=4)

    Note over C,S: Bước 2: Bơm dữ liệu (Chunk 1 bị drop)
    C->>S: DATA 0
    S-->>C: ACK(seq=1, wnd=3) -> base tăng lên 1
    Note over C: DATA 1 bị rớt giả lập (chance loss_pct)
    C->>S: DATA 2
    S-->>C: ACK(seq=1, wnd=3) [ACK trùng lặp lần 1]
    C->>S: DATA 3
    S-->>C: ACK(seq=1, wnd=3) [ACK trùng lặp lần 2]

    Note over C,S: Bước 3: Fast Retransmit khi nhận đủ 3 ACK trùng
    Note over C: Client nhận 3 lần ACK(seq=1)<br/>=> Kích hoạt Fast Retransmit DATA 1 ngay!
    C->>S: DATA 1 (Gửi lại)
    Note over S: DATA 1 đến nơi lấp đầy bộ đệm (0, 1, 2, 3)<br/>expected nhảy vọt từ 1 lên 4<br/>wnd = 0 + 4 - 4 = 0 (Cửa sổ đóng hoàn toàn)
    S-->>C: ACK(seq=4, wnd=0)

    Note over C,S: Bước 4: Điều khiển luồng Zero-Window
    Note over C: Nhận ACK(4, 0) => base=4, edge=4 => Dừng gửi!
    Note over S: Ghi xong Chunk 0 xuống đĩa: next_write=1<br/>wnd = 1 + 4 - 4 = 1
    S-->>C: ACK(seq=4, wnd=1) [Gửi ngay để mở lại cửa sổ]

    Note over C,S: Bước 5: Tiếp tục gửi chunk tiếp theo
    Note over C: Nhận ACK(4, 1) => edge=5 => Tiếp tục gửi!
    C->>S: DATA 4
```

#### Bảng chi tiết diễn biến trạng thái các biến số qua từng bước

| Bước | Hành động | Trạng thái Client (`base`, `next`, `edge`) | Trạng thái Server (`expected`, `next_write`, `wnd`) | Ghi chú kỹ thuật chuyên sâu |
| :---: | :--- | :--- | :--- | :--- |
| **1** | Bắt tay ban đầu | `base = 0`, `next = 0`, `edge = 4` | `expected = 0`, `next_write = 0`, `wnd = 4` | Thỏa thuận kích thước bộ đệm ban đầu $B=4$. |
| **2** | Client gửi Chunk 0 | `base = 0`, `next = 1`, `edge = 4` | Nhận Chunk 0 $\rightarrow$ `expected = 1`, `wnd = 3` | Server gửi phản hồi `ACK(seq=1, wnd=3)`. |
| **3** | Client gửi Chunk 1 | `base = 0`, `next = 2`, `edge = 4` | (Không nhận được gì) | Chunk 1 bị rớt do giả lập lỗi (`Loss%`). |
| **4** | Client gửi Chunk 2 | `base = 0`, `next = 3`, `edge = 4` | Nhận Chunk 2 $\rightarrow$ lưu slot 2, `expected = 1` | Server gửi `ACK(seq=1, wnd=3)` (ACK trùng lần 1). |
| **5** | Client nhận ACK 0 | `base = 1`, `next = 3`, `edge = 4` | (Server đang chờ) | Client tịnh tiến `base` lên 1, reset `rto_ms = 200`. |
| **6** | Client gửi Chunk 3 | `base = 1`, `next = 4`, `edge = 4` | Nhận Chunk 3 $\rightarrow$ lưu slot 3, `expected = 1` | Server gửi `ACK(seq=1, wnd=3)` (ACK trùng lần 2). |
| **7** | Client nhận đủ 3 ACK(1) | `dup_ack_count == 3` | (Server đang chờ) | **Fast Retransmit!** Client gửi lại Chunk 1 ngay lập tức. |
| **8** | Server nhận lại Chunk 1 | (Client chờ ACK) | `expected` nhảy vọt lên 4, `wnd = 0` | Server lấp đủ 4 chunk, gửi `ACK(seq=4, wnd=0)`. |
| **9** | Client nhận ACK(4, 0) | `base = 4`, `next = 4`, `edge = 4` | `wnd = 0` | `edge <= base`: Cửa sổ đóng, Client dừng gửi. |
| **10**| Server ghi đĩa Chunk 0 | (Client đang dừng) | `next_write = 1`, `wnd = 1` | Server gửi ngay `ACK(seq=4, wnd=1)` để mở cửa sổ. |
| **11**| Client nhận ACK mở cửa sổ | `base = 4`, `next = 4`, `edge = 5` | `wnd = 1` | `edge > next`: Cửa sổ mở lại, Client gửi tiếp Chunk 4! |

---

## 5. Cơ chế tin cậy & 4 Quan hệ bất biến then chốt

### 5.1. Bảng tóm tắt các tham số giao thức (`proto.h`)
| Tên tham số | Giá trị chuẩn | Ý nghĩa kỹ thuật |
| :--- | :---: | :--- |
| `CHUNK_SIZE` | 4096 bytes | Kích thước dữ liệu chuẩn của một chunk (1 block trang nhớ Linux) |
| `HDR_LEN` | 16 bytes | Độ dài tiêu đề khung tin cố định |
| `MAX_PAYLOAD`| 4608 bytes | Kích thước tối đa của payload một khung tin |
| `MAX_INFLIGHT`| 256 chunks | Giới hạn số chunk tối đa được phép đang bay chưa có ACK |
| `RTO_INIT_MS`| 200 ms | Thời gian timeout truyền lại ban đầu |
| `RTO_MAX_MS` | 3000 ms | Thời gian timeout truyền lại tối đa sau khi nhân đôi |
| `PERSIST_MS` | 200 ms | Chu kỳ gửi khung `T_PROBE` khi cửa sổ bằng 0 |
| `IDLE_MS` | 30000 ms | Thời gian tối đa server chờ client trước khi hủy phiên |

### 5.2. Bốn quan hệ bất biến cần bảo đảm (Invariants)
1. **Số lần truyền lại của Client $\ge$ tổng số lỗi giả lập (`dropped` + `corrupted`):** Mọi gói bị bỏ rơi hoặc hỏng đều phải được phát hiện và gửi lại thành công.
2. **Số khung `bad CRC` trên Server $\equiv$ số khung `corrupted` trên Client:** Server phát hiện chính xác 100% các byte bị làm hỏng sau khi đóng gói.
3. **Chỉ số `outside window` trên Server luôn bằng $0$:** Client kiểm soát chặt chẽ điều kiện `next < edge`, tuyệt đối không bao giờ gửi vượt quá cửa sổ nhận mà server công bố.
4. **Mức chiếm dụng đỉnh `peak` của bộ đệm Server $\le$ `BufferChunks`:** Bộ đệm mảng vòng không bao giờ bị tràn.

---

## 6. Bộ câu hỏi phản biện bảo vệ bài tập (VIVA / Q&A)

### Câu 1: Tại sao cả hai đầu Client và Server bắt buộc phải kích hoạt cờ `TCP_NODELAY`?
**Trả lời:**
Theo mặc định, ngăn xếp TCP kích hoạt thuật toán Nagle (`Nagle's Algorithm`). Thuật toán này trì hoãn các gói tin nhỏ (nhỏ hơn kích thước MSS) lại trong bộ đệm tầng transport và chỉ đẩy đi khi đã nhận được ACK của gói tin trước hoặc khi bộ đệm gom đủ một gói lớn.
Trong HW7, các khung điều khiển `T_ACK` và `T_PROBE` có kích thước rất nhỏ (chỉ đúng 16 byte header, không có payload). Nếu bật Nagle, các khung ACK phản hồi sẽ bị hệ điều hành giữ lại từ 40ms đến 200ms để chờ gom gói, làm tê liệt tốc độ trượt của cửa sổ truyền và khiến RTO của client bị timeout giả tạo liên tục. Việc đặt `setsockopt(..., IPPROTO_TCP, TCP_NODELAY, &opt, ...)` giúp vô hiệu hóa thuật toán Nagle, đảm bảo các khung ACK nhỏ được đẩy tức thì ra dây mạng.

---

### Câu 2: Khi nhận một khung tin có CRC32 bị sai, tại sao Server không ngắt kết nối ngay mà vẫn phải đọc hết payload rồi mới loại bỏ?
**Trả lời:**
TCP là giao thức hướng dòng byte (*Byte-stream*), không phân tách ranh giới bản tin (*Message Boundaries*). Khi Client gửi liên tiếp các khung tin, dữ liệu nằm nối tiếp nhau trên cùng một luồng byte liên tục.
Hàm `recv_frame()` đọc 16 byte header trước và biết được chiều dài payload là `len` byte. Nếu thấy CRC32 sai mà không đọc `len` byte payload ra khỏi socket, thì ở lần gọi `recv_frame()` tiếp theo, hàm sẽ đọc nhầm dữ liệu payload của khung cũ làm header của khung mới $\rightarrow$ toàn bộ luồng byte bị lệch ranh giới và giao thức sụp đổ hoàn toàn.
Do đó, Server **bắt buộc phải đọc trọn vẹn `len` byte payload** ra khỏi socket để luồng byte được xả sạch, đưa con trỏ đọc đến đúng vị trí bắt đầu của khung tin tiếp theo rồi mới âm thầm hủy khung lỗi.

---

### Câu 3: Làm thế nào chương trình đảm bảo dung lượng RAM là $O(1)$ ở Client và $O(B)$ ở Server khi truyền file 100GB?
**Trả lời:**
- **Ở Client:**
  - Client tuyệt đối không bao giờ dùng `malloc()` một mảng lớn để chứa toàn bộ file.
  - Mã băm MD5 được tính trước bằng hàm `md5_fd_hex()` đọc từng khối 64KB (`pread`) rồi giải phóng.
  - Khi gửi dữ liệu hoặc truyền lại, Client chỉ cấp phát một mảng đệm 4096 byte trên stack, dùng `pread(fd, buf, len, offset)` đọc trực tiếp từ đĩa rồi gửi thẳng ra socket $\Rightarrow$ RAM Client giữ mức cố định $O(1)$.
- **Ở Server:**
  - Server chỉ cấp phát mảng vòng gồm đúng $B = \text{buf\_chunks}$ ô nhớ (`chunk_slot_t *slots = calloc(B, ...)`).
  - Khi một chunk được ghi xuống đĩa, ô nhớ đó được đánh dấu trống (`present = 0`) để tái sử dụng cho chunk tiếp theo cách đó đúng $B$ vị trí.
  - Mã băm MD5 được băm theo dòng (`md5_update`) khi ghi từng chunk xuống file $\Rightarrow$ RAM Server chỉ tỷ lệ với $B$ ($O(B)$), hoàn toàn độc lập với dung lượng file tải lên.

---

### Câu 4: Cơ chế Fast Retransmit (3 ACK trùng) hoạt động như thế nào và đem lại lợi ích gì?
**Trả lời:**
Khi một chunk (ví dụ chunk $k$) bị mất trên đường truyền nhưng các chunk phía sau ($k+1, k+2, k+3$) vẫn đến được server:
- Server nhận được các chunk đến sau nhưng do thiếu chunk $k$, Server vẫn gửi ACK với `seq = k` (ACK tích lũy: báo hiệu chunk $k$ vẫn là chunk đầu tiên còn thiếu).
- Khi Client nhận liên tiếp 3 lần khung ACK có cùng `seq == base == k`, Client suy luận chắc chắn rằng chunk $k$ đã bị thất lạc trong mạng.
- **Lợi ích:** Client truyền lại chunk $k$ ngay lập tức mà không cần phải chờ hết khoảng thời gian RTO (200ms đến 3000ms), giúp phục hồi gói tin bị mất với độ trễ thấp nhất và duy trì thông lượng cao cho đường truyền.

---

### Câu 5: Hiện tượng Zero-Window là gì? Tại sao phải cần đến Persist Timer và khung `T_PROBE`?
**Trả lời:**
- **Hiện tượng Zero-Window:** Khi đĩa của Server ghi chậm (`DrainMs` lớn) hoặc ứng dụng xử lý chậm, bộ đệm nhận $B$ ô bị lấp đầy. Server gửi ACK với `wnd = 0`. Client nhận được `wnd = 0` sẽ dừng toàn bộ việc gửi chunk mới để chống tràn bộ đệm.
- **Nguy cơ Deadlock (Kẹt chết):** Khi Server ghi xong một chunk xuống đĩa, Server gửi một khung ACK mở cửa sổ (`wnd > 0`) cho Client. Nếu khung ACK mở cửa sổ này vô tình bị mất trên mạng (do `AckLoss%`):
  - Client vẫn nghĩ cửa sổ nhận của Server bằng 0 nên tiếp tục ngồi chờ.
  - Server nghĩ Client đã nhận được ACK mở cửa sổ nên cũng ngồi chờ Client gửi dữ liệu tiếp theo.
  - Cả hai phía chờ nhau mãi mãi $\rightarrow$ Deadlock!
- **Giải pháp Persist Timer & `T_PROBE`:** Khi cửa sổ bằng 0, Client kích hoạt Persist Timer định kỳ mỗi 200ms gửi một khung `T_PROBE` (thăm dò). Server khi nhận `T_PROBE` lập tức trả lời bằng một khung ACK chứa kích thước cửa sổ hiện tại. Nhờ đó, nếu ACK mở cửa sổ trước đó bị mất, Client sẽ nhanh chóng biết được cửa sổ đã mở lại qua phản hồi của `T_PROBE` và thoát khỏi tình trạng bế tắc.

---

### Câu 6: Tại sao độ trễ `DrainMs` của Server bắt buộc phải cài đặt bằng timeout của hàm `poll()` mà không được dùng `sleep()`?
**Trả lời:**
Nếu dùng hàm `sleep(drain_ms)`:
- Toàn bộ luồng thực thi của tiến trình con bị treo (blocking).
- Trong khoảng thời gian đó, các khung tin từ Client (như các chunk dữ liệu mới, khung `T_PROBE`, hoặc khung `T_FEND`) gửi tới socket sẽ bị dồn ứ trong hàng đợi của hệ điều hành mà không được đọc ra.
- Server không thể phản hồi ACK kịp thời, khiến Client tưởng mất gói và kích hoạt timeout retransmit hàng loạt một cách sai lệch.
- Khi sử dụng tham số timeout của hàm `poll(&pfd, 1, timeout)`:
  - Nếu socket có dữ liệu đến trước khi hết thời gian `DrainMs`, hàm `poll()` sẽ lập tức đánh thức tiến trình dậy để đọc khung tin và phản hồi ACK ngay.
  - Khi hết thời gian `DrainMs`, hàm `poll()` trả về 0 để tiến trình thực hiện thao tác ghi chunk tiếp theo xuống đĩa.
  - Nhờ đó, Server vừa đảm bảo độ trễ ghi đĩa, vừa liên tục tiếp nhận và xác nhận các khung tin mạng mà không làm đứt đoạn luồng truyền.

---

### Câu 7: Khi một Client bị ngắt đột ngột (ví dụ người dùng ấn `Ctrl+C` hoặc lệnh `kill -9`), Server xử lý dọn dẹp như thế nào để không để lại file rác và không bị tiến trình ma (Zombie)?
**Trả lời:**
1. **Dọn dẹp file rác:**
   Khi tiến trình Client bị tắt đột ngột, hệ điều hành sẽ tự động gửi gói cờ `FIN` hoặc `RST` qua TCP socket. Khi Server gọi `recv_frame()`, hàm `recv()` trả về 0 hoặc lỗi, dẫn đến mã trả về `RF_EOF` hoặc `RF_ERR`.
   Server ngay lập tức:
   - Đóng file descriptor đang mở (`close(fd)`).
   - Gọi hàm `unlink(target_path)` để xóa sạch tệp tin đang ghi dở khỏi thư mục `received_files/`.
   - In thông báo: `Transfer aborted at chunk X/Y: connection lost.` và `Partial file removed.`.
   - Giải phóng bộ đệm động (`free(slots)`) và gọi `exit(0)` kết thúc tiến trình con.
2. **Ngăn chặn tiến trình ma (Zombie Process):**
   Khi tiến trình con kết thúc qua `exit(0)`, nó trở thành trạng thái Zombie chờ tiến trình cha thu hồi mã trạng thái. Ở tiến trình cha, chúng ta đã đăng ký handler cho tín hiệu `SIGCHLD`:
   ```c
   static void sigchld_handler(int sig) {
       (void)sig;
       int saved_errno = errno;
       while (waitpid(-1, NULL, WNOHANG) > 0);
       errno = saved_errno;
   }
   ```
   Hàm `waitpid(-1, NULL, WNOHANG)` dọn dẹp toàn bộ các tiến trình con đã kết thúc ngay trong nền mà không làm gián đoạn vòng lặp `accept()` của cha. Do đó, hệ thống hoàn toàn sạch sẽ, không có bất kỳ tiến trình Zombie nào tồn tại.
