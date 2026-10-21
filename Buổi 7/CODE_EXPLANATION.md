# TÀI LIỆU GIẢI THÍCH CHI TIẾT MÃ NGUỒN (HW7 - IT4062)
## Truyền tệp lớn tin cậy qua TCP Socket bằng Cửa sổ trượt (Sliding Window)

---

## MỤC LỤC
1. [Tổng quan kiến trúc & Giao thức tầng ứng dụng](#1-tổng-quan-kiến-trúc--giao-thức-tầng-ứng-dụng)
2. [Cấu trúc khung tin & Giao thức mạng (`proto.h` và `net.c`)](#2-cấu-trúc-khung-tin--giao-thức-mạng-protoh-và-netc)
3. [Giải thích chi tiết mã nguồn Server (`server.c`)](#3-giải-thích-chi-tiết-mã-nguồn-server-serverc)
4. [Giải thích chi tiết mã nguồn Client (`client.c`)](#4-giải-thích-chi-tiết-mã-nguồn-client-clientc)
5. [Cơ chế tin cậy & Giải thuật then chốt](#5-cơ-chế-tin-cậy--giải-thuật-then-chốt)
6. [Bộ câu hỏi phản biện bảo vệ bài tập (VIVA / Q&A)](#6-bộ-câu-hỏi-phản-biện-bảo-vệ-bài-tập-viva--qa)

---

## 1. Tổng quan kiến trúc & Giao thức tầng ứng dụng

### 1.1. Bối cảnh bài toán
Trong các bài toán truyền nhận tệp thông thường trên TCP (như HW6), dữ liệu thường được truyền liên tục và giới hạn kích thước (dưới 10MB) bằng cách đọc toàn bộ file vào RAM rồi gửi một mạch qua hàm `send()`.
Ở **HW7**, chúng ta giải quyết bài toán thực tế trong mạng truyền số liệu:
- **Tệp tin có kích thước bất kỳ (từ 0 byte tới hàng chục GB):** Cả Client và Server tuyệt đối không nạp toàn bộ file vào RAM.
- **Tự quản lý độ tin cậy và điều khiển luồng (Application-Level Framing & Reliability):** Dù TCP bản thân là giao thức tin cậy, trong bài tập này chúng ta xây dựng một giao thức tin cậy **ở tầng ứng dụng** mô phỏng đầy đủ các cơ chế của TCP chuẩn:
  - Chia nhỏ file thành các chunk 4096 byte.
  - Đánh số thứ tự tuần tự (`seq`).
  - Kiểm tra toàn vẹn bằng mã `CRC32`.
  - Xác nhận bằng ACK tích lũy (`Cumulative ACK`).
  - Điều khiển luồng bằng cửa sổ thông báo của bộ đệm nhận (`Flow Control / Advertised Window`).
  - Truyền lại nhanh khi nhận 3 ACK trùng lặp (`Fast Retransmit`).
  - Truyền lại khi hết hạn thời gian (`RTO Timeout`) với cơ chế nhân đôi thời gian chờ (`Exponential Backoff`).
  - Thăm dò khi cửa sổ đóng bằng 0 (`Zero-Window Probing`).
  - Giả lập lỗi mạng: mất gói (`Loss%`), hỏng dữ liệu (`Corrupt%`), mất xác nhận (`AckLoss%`), và ghi đĩa chậm (`DrainMs`).

```mermaid
graph TD
    subgraph Client
        C1[File trên đĩa] -->|pread O_1 RAM| C2[Cửa sổ trượt Sliding Window]
        C2 -->|Loss% / Corrupt%| C3[send_all qua TCP Socket]
        C4[recv_all ACK / PROBE response] --> C2
    end
    subgraph Server
        S1[recv_all qua TCP Socket] -->|Kiểm tra CRC32| S2[Circular Buffer B slots]
        S2 -->|Ghi đĩa tuần tự DrainMs| S3[File lưu trữ received_files]
        S2 -->|AckLoss%| S4[Cumulative ACK / Window Update]
    end
    C3 -->|TCP Stream| S1
    S4 -->|TCP Stream| C4
```

---

## 2. Cấu trúc khung tin & Giao thức mạng (`proto.h` và `net.c`)

### 2.1. Định dạng khung tin chuẩn (Application Frame Format)
Mọi thông điệp trao đổi giữa Client và Server trong cả hai chiều đều tuân thủ cấu trúc khung gồm **Header 16 byte cố định** và **Payload tùy biến**:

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

| Trường | Kích thước | Thứ tự byte | Ý nghĩa |
| :--- | :---: | :---: | :--- |
| `type` | 1 byte | - | Loại khung (`T_STR`, `T_DATA`, `T_ACK`, `T_FBEGIN`, `T_FEND`, `T_FMD5`, `T_PROBE`, `T_ERR`, ...) |
| `flags` | 1 byte | - | Dự trữ, luôn bằng `0` |
| `wnd` | 2 bytes | Big-Endian | Số ô còn trống của bộ đệm nhận (chỉ dùng trong `T_ACK`, các khung khác = 0) |
| `seq` | 4 bytes | Big-Endian | Chỉ số chunk (`DATA`), số thứ tự chunk tiếp theo cần nhận (`ACK`), hoặc tổng số chunk (`FEND`) |
| `len` | 4 bytes | Big-Endian | Chiều dài thực tế của payload (tối đa `MAX_PAYLOAD = 4608`) |
| `crc32`| 4 bytes | Big-Endian | Mã băm CRC32 tính trên 12 byte đầu của header ghép với toàn bộ `len` byte payload |

### 2.2. Chi tiết các hàm mạng trong `net.c`

#### 1. `send_all(int fd, const void *buf, size_t n)`
- **Vấn đề kỹ thuật:** Lệnh `send()` của hệ điều hành trên TCP stream không đảm bảo gửi hết toàn bộ $n$ byte trong một lần gọi (gọi là *partial write*). Ngoài ra, nếu có tín hiệu (signal) can thiệp, hàm có thể bị ngắt với mã lỗi `EINTR`.
- **Giải pháp:** Sử dụng vòng lặp `while (total < n)` tích lũy số byte đã gửi. Dùng cờ `MSG_NOSIGNAL` để tránh tiến trình bị hệ điều hành phát tín hiệu `SIGPIPE` làm crash chương trình khi đối phương ngắt kết nối đột ngột.

#### 2. `recv_all(int fd, void *buf, size_t n)`
- **Vấn đề kỹ thuật:** Tương tự `send()`, hàm `recv()` trên TCP stream có thể chỉ trả về một phần dữ liệu (*partial read*).
- **Giải pháp:** Vòng lặp `while (total < n)` nhận liên tục cho tới khi đủ $n$ byte.
- **Giá trị trả về:**
  - Trả về $n$ nếu nhận đủ.
  - Trả về `0` nếu kết nối đóng ngay tại ranh giới (`total == 0`).
  - Trả về `-1` nếu đứt kết nối giữa chừng (`0 < total < n`) hoặc lỗi I/O.

#### 3. `build_frame(...)`
- Đóng gói các trường header theo chuẩn **Big-Endian** thông qua các macro `put16`, `put32` để tránh hiện tượng sai lệch do padding của struct hoặc kiến trúc CPU (Little-Endian của x86).
- Tính `crc32_calc` trên 12 byte đầu tiên của header, sau đó nối tiếp tính trên payload, và ghi giá trị CRC vào 4 byte cuối của header (byte 12..15).

#### 4. `recv_frame(int fd, frame_hdr_t *h, uint8_t *payload)`
- **Quy tắc bất biến sống còn trên TCP Stream:**
  1. Đọc đúng 16 byte header bằng `recv_all()`.
  2. Giải mã các trường header (`get16`, `get32`).
  3. Nếu `h->len > MAX_PAYLOAD`, trả về `RF_PROTO` (lỗi giao thức).
  4. Nếu `h->len > 0`, **bắt buộc phải gọi `recv_all()` đọc hết `len` byte payload ra khỏi socket** trước khi kiểm tra CRC32!
  5. Nếu CRC32 sai, trả về `RF_CRC`. Do toàn bộ payload đã được rút khỏi socket stream, con trỏ đọc của luồng TCP vẫn nằm chính xác ở byte đầu tiên của header kế tiếp, **không làm lệch ranh giới khung tin tiếp theo**.

---

## 3. Giải thích chi tiết mã nguồn Server (`server.c`)

### 3.1. Vòng đời tiến trình & Khởi tạo (`main`)
1. **Kiểm tra tham số dòng lệnh:**
   - Cú pháp: `./server <PortNumber> [BufferChunks] [DrainMs] [AckLoss%]`
   - Cổng phải nằm trong khoảng $1 - 65535$.
   - `BufferChunks` ($1 - 4096$, mặc định 16): Xác định kích thước bộ đệm nhận $B$.
   - `DrainMs` ($0 - 10000$, mặc định 0): Độ trễ giả lập ghi đĩa chậm.
   - `AckLoss%` ($0 - 90$, mặc định 0): Xác suất bỏ gửi ACK.
2. **Xử lý tiến trình ma (Zombie Processes):**
   - Thiết lập `sigaction` cho tín hiệu `SIGCHLD` với handler `sigchld_handler`.
   - Trong handler, gọi `waitpid(-1, NULL, WNOHANG)` trong vòng lặp để thu dọn tài nguyên của các tiến trình con đã kết thúc ngay lập tức.
3. **Mô hình phục vụ song song đa tiến trình (`fork`):**
   - Tiến trình cha chỉ đảm nhận việc `listen()` và `accept()`.
   - Khi có client kết nối: gọi `fork()`.
     - Tiến trình cha: đóng socket kết nối `conn_sock` và tiếp tục chờ kết nối mới.
     - Tiến trình con: đóng socket lắng nghe `listen_sock`, kích hoạt tùy chọn `TCP_NODELAY` qua `setsockopt` (vô hiệu hóa thuật toán Nagle để các khung ACK 16-byte được gửi đi tức thì mà không bị trễ), khởi tạo seed ngẫu nhiên độc lập `srand(time(NULL) ^ getpid())`, gọi `serve_client()`, và thoát sạch sẽ khi client ngắt kết nối.

### 3.2. Chế độ 1: Xử lý chuỗi ký tự (`T_STR`)
- Khi nhận khung có `type == T_STR`:
  - Kiểm tra hợp lệ: Chuỗi chỉ chứa chữ cái và số (`isalnum`).
  - Nếu chứa ký tự đặc biệt hoặc dấu cách: Server gửi khung `T_ERR` chứa thông báo lỗi `"Error: String contains non-alphanumeric characters"`.
  - Nếu hợp lệ: Tính mã băm MD5 in hoa dạng 32 ký tự hex, gọi hàm `split_md5()` tách riêng chuỗi ký tự chữ cái và chuỗi chữ số, sau đó gửi lần lượt về client bằng 2 khung `T_LETTERS` và `T_DIGITS`.

### 3.3. Chế độ 2: Xử lý truyền tệp tin (`handle_file_transfer`)

#### 1. Bộ đệm vòng (Circular Buffer)
```c
typedef struct {
    uint8_t  data[CHUNK_SIZE]; /* Dữ liệu tối đa 4096 byte */
    uint32_t len;              /* Số byte thực tế của chunk */
    uint32_t seq;              /* Chỉ số chunk thực tế đang lưu */
    int      present;          /* Cờ đánh dấu ô đang có dữ liệu hay trống */
} chunk_slot_t;
```
- Server cấp phát động `slots = calloc(buf_chunks, sizeof(chunk_slot_t))`.
- Dung lượng RAM máy chủ sử dụng chỉ là $B \times \text{sizeof(chunk\_slot\_t)}$, hoàn toàn độc lập với kích thước file (dù file 100MB hay 10GB thì RAM vẫn không đổi).

#### 2. Biến điều khiển cửa sổ nhận
- **`expected`**: Chỉ số của chunk nhỏ nhất chưa nhận được. Mọi chunk có chỉ số $< \text{expected}$ đều đã được nhận trọn vẹn.
- **`next_write`**: Chỉ số của chunk nhỏ nhất chưa được ghi xuống đĩa.
- **Cửa sổ nhận hợp lệ:** Một chunk $s$ chỉ được tiếp nhận khi:
  $$\text{expected} \le s < \text{next\_write} + B$$
  Chunk được lưu tại ô `slots[s % B]`.

#### 3. Bộ máy sự kiện hướng sự kiện đơn luồng (`poll()`)
Server sử dụng **một lời gọi hàm `poll()` duy nhất** để quản lý cả 2 việc: nhận dữ liệu từ mạng và chờ ghi đĩa chậm:
```c
int poll_timeout = 0;
long long now = now_ms();
if (next_write < expected) {
    if (now < next_drain_time) {
        poll_timeout = (int)(next_drain_time - now);
    } else {
        poll_timeout = 0; /* Đã đến hạn, ghi đĩa ngay */
    }
} else {
    /* Chờ dữ liệu mới từ Client, timeout tối đa 30s (IDLE_MS) */
    poll_timeout = (int)(IDLE_MS - idle);
}
int pr = poll(&pfd, 1, poll_timeout);
```
- **Tại sao không dùng `sleep()`?** Nếu dùng `sleep(drain_ms)`, tiến trình sẽ bị "đóng băng", không thể đọc dữ liệu từ socket và không thể phản hồi ACK cho các chunk đang tới, dẫn đến client bị timeout oan uổng. Sử dụng timeout của `poll()` cho phép server vẫn xử lý các khung tin đến trong thời gian chờ ghi đĩa.

#### 4. Tiếp nhận khung `T_DATA` và gửi ACK tích lũy
- Khi nhận khung `T_DATA` với số thứ tự $s$:
  - $s < \text{expected}$: Chunk trùng lặp (duplicate) $\rightarrow$ tăng `dups++`.
  - $s \ge \text{next\_write} + B$: Nằm ngoài cửa sổ nhận $\rightarrow$ tăng `outside_window++`.
  - $\text{expected} \le s < \text{next\_write} + B$: Nằm trong cửa sổ nhận:
    - Nếu $s > \text{expected}$: Chunk đến sai thứ tự (out-of-order) $\rightarrow$ tăng `out_of_order++`.
    - Ghi dữ liệu vào `slots[s % B]` và đánh dấu `present = 1`, `seq = s`.
    - Nếu $s == \text{expected}$: Tịnh tiến `expected` liên tục qua các slot kế tiếp đã có sẵn dữ liệu:
      ```c
      while (expected < total_chunks &&
             expected < next_write + B &&
             slots[expected % B].present &&
             slots[expected % B].seq == expected) {
          expected++;
      }
      ```
- Tính toán kích thước cửa sổ còn trống:
  $$\text{wnd} = \text{next\_write} + B - \text{expected}$$
- Gửi khung `T_ACK` với `seq = expected`, `wnd`. Nếu hàm giả lập `chance(ack_loss)` trả về đúng, server sẽ bỏ qua không gọi `send_frame` và tăng `acks_dropped++`.

#### 5. Cơ chế mở lại cửa sổ (Window Update ACK)
Khi cửa sổ nhận bị đầy (`wnd == 0`), client sẽ ngừng gửi chunk mới. Khi server ghi xong một chunk xuống đĩa, `next_write` tăng lên $1$, khiến `wnd` chuyển từ $0$ thành $> 0$. Server phát hiện sự kiện này:
```c
if (old_wnd == 0 && new_wnd > 0) {
    send_frame(sock, T_ACK, new_wnd, expected, NULL, 0);
}
```
Khung ACK cập nhật mở cửa sổ được gửi ngay lập tức để đánh thức client tiếp tục gửi dữ liệu.

#### 6. Xử lý khung thăm dò `T_PROBE`
Nếu khung ACK mở cửa sổ ở trên bị mất do `AckLoss%`, Client sẽ rơi vào trạng thái bế tắc (Deadlock) vì Client nghĩ cửa sổ vẫn bằng 0, còn Server nghĩ Client đã biết cửa sổ mở.
Client sẽ định kỳ gửi khung `T_PROBE`. Khi nhận được `T_PROBE`, Server lập tức gửi lại khung `T_ACK` với trạng thái hiện tại (`seq = expected, wnd`).

#### 7. Kết thúc truyền (`T_FEND`) & Tính MD5 dòng
- Khi nhận được `T_FEND`: Server ghi nốt toàn bộ các chunk còn tồn trong buffer (từ `next_write` đến `expected`) xuống đĩa, bỏ qua độ trễ `DrainMs`.
- Mã băm MD5 được cập nhật liên tục qua hàm `md5_update()` sau mỗi chunk ghi đĩa. Khi kết thúc, gọi `md5_final_hex()` để lấy chuỗi 32 ký tự hex in hoa và gửi khung `T_FMD5` cho client.
- Nếu là file text không chứa byte null (`\0`) và kích thước $\le 64\text{ KB}$, Server đọc và in toàn bộ nội dung file ra màn hình giữa 2 đường viền banner.
- In bảng thống kê chi tiết theo đúng format mẫu.

#### 8. Dọn dẹp an toàn khi Client gặp sự cố
Nếu Client bị ngắt đột ngột (`kill -9`, đứt cáp) hoặc im lặng quá 30 giây:
Server lập tức đóng file, gọi `unlink(target_path)` để xóa sạch tệp tin ghi dở, in thông báo `Partial file removed.` và giải phóng bộ nhớ, không để lại rác trên hệ thống.

---

## 4. Giải thích chi tiết mã nguồn Client (`client.c`)

### 4.1. Khởi động và Giao diện Menu tương tác
- Cú pháp: `./client <IPAddress> <PortNumber> [Loss%] [Corrupt%]`
- Vòng lặp hiển thị Menu chuẩn:
  - `1. Send any string`: Nhập chuỗi gửi lên Server. Nhấn Enter rỗng quay lại Menu.
  - `2. Send file content`: Nhập đường dẫn tệp để truyền.
  - `3. Exit`: Gửi đóng kết nối và thoát.
  - Hỗ trợ kết thúc luồng nhập `EOF` (Ctrl+D hoặc chuyển hướng file `< input.txt`).

### 4.2. Chế độ 2: Truyền tệp theo Cửa sổ trượt (`handle_mode_2`)

#### 1. Kiểm tra sơ bộ tại Client ($O(1)$ RAM)
- Nhập đường dẫn: Nếu rỗng, in `"Empty path, returning to menu."`.
- Kiểm tra bằng `stat()`: Tệp phải tồn tại và là tệp thông thường (`S_ISREG`).
- **Tính trước MD5 cục bộ:** Gọi hàm `md5_fd_hex(fd, local_md5)` đọc tệp theo từng khối 64KB để tính mã băm MD5 chuẩn mà không nạp toàn bộ file vào RAM.
- Tính tổng số chunk: $\text{total\_chunks} = \lceil \text{file\_size} / 4096 \rceil$. Với file 0 byte, $\text{total\_chunks} = 0$.

#### 2. Thỏa thuận bắt tay ban đầu
- Gửi khung `T_FBEGIN` chứa 8 byte kích thước tệp (big-endian) và tên tệp rút gọn (`extract_basename`).
- Dùng `poll()` chờ tối đa 5 giây nhận phản hồi ban đầu:
  - Nếu nhận `T_ERR`: In lỗi từ server (ví dụ: tên file không hợp lệ) và quay về Menu.
  - Nếu nhận `T_ACK`: Lấy kích thước cửa sổ nhận ban đầu `wnd`, khởi tạo ranh giới trên của cửa sổ: `edge = h.seq + h.wnd`.

#### 3. Biến quản lý Cửa sổ trượt Client
- `base`: Chỉ số chunk nhỏ nhất chưa được xác nhận ACK.
- `next`: Chỉ số chunk kế tiếp sẽ gửi lần đầu tiên.
- `edge`: Ranh giới trên server cho phép gửi (`next < edge`).
- `dup_ack_count`: Bộ đếm số lần nhận ACK trùng lặp liên tiếp cho chunk `base`.
- `timer_running`, `timer_deadline`, `rto_ms`: Bộ hẹn giờ truyền lại (RTO), khởi tạo với `RTO_INIT_MS = 200`.
- `persist_deadline`: Bộ hẹn giờ gửi khung `T_PROBE` khi cửa sổ đóng bằng 0 (`PERSIST_MS = 200`).

#### 4. Vòng lặp truyền tệp Cửa sổ trượt
Vòng lặp chạy trong khi `base < total_chunks`:

1. **Gửi các chunk mới trong cửa sổ:**
   Trong khi thỏa mãn đồng thời 3 điều kiện:
   $$\text{next} < \text{total\_chunks} \quad \text{và} \quad \text{next} < \text{edge} \quad \text{và} \quad \text{next} < \text{base} + 256$$
   - Đọc trực tiếp chunk từ đĩa bằng `pread(fd, payload, chunk_len, offset)`.
   - Đóng khung tin chuẩn bằng `build_frame()` (tính CRC32 chuẩn).
   - **Giả lập lỗi:**
     - Nếu `chance(loss_pct)`: Bỏ qua không gọi `send_all()`, tăng `faults_dropped++`.
     - Nếu `chance(corrupt_pct)`: Đảo 1 byte payload **sau khi đã tính CRC** (`frame_buf[HDR_LEN] ^= 0xFF`), tăng `faults_corrupted++`.
     - Ngược lại: Gửi khung tin bình thường qua `send_all()`.
   - Nếu bộ hẹn giờ chưa chạy: Bật timer cho chunk `base` (`timer_deadline = now_ms() + rto_ms`).
   - Tăng `next++`.

2. **Kiểm tra trạng thái Cửa sổ 0 (Zero-Window):**
   Nếu `base < total_chunks && edge <= base`: Cửa sổ nhận đã đóng hoàn toàn và không còn chunk nào đang bay.
   Client kích hoạt bộ hẹn giờ thăm dò: `persist_deadline = now_ms() + PERSIST_MS`.

3. **Chờ sự kiện bằng `poll()`:**
   Tính `poll_timeout` bằng khoảng thời gian đến sự kiện sớm nhất (`timer_deadline` hoặc `persist_deadline`).
   Gọi `poll(&pfd, 1, poll_timeout)`.

4. **Xử lý khung `T_ACK` nhận về:**
   - **Trường hợp ACK mới (`ack.seq > base`):**
     - Dịch cửa sổ: `base = ack.seq`.
     - Cập nhật ranh giới: `edge = ack.seq + ack.wnd`.
     - Reset số ACK trùng: `dup_ack_count = 0`.
     - Reset thời gian RTO về ban đầu: `rto_ms = RTO_INIT_MS (200 ms)`.
     - Nếu vẫn còn chunk chưa ACK (`base < next`): Khởi động lại timer cho `base` mới.
     - Nếu đã ACK hết chunk đang gửi (`base == next`): Tắt timer (`timer_running = 0`).
     - Nếu `ack.wnd > 0`: Hủy persist timer (`persist_deadline = 0`).
   - **Trường hợp ACK trùng lặp (`ack.seq == base`):**
     - Cập nhật ranh giới: `edge = ack.seq + ack.wnd`.
     - Tăng bộ đếm: `dup_ack_count++`.
     - **Fast Retransmit:** Khi `dup_ack_count == 3`, Client hiểu rằng chunk `base` đã bị mất trên mạng (do các chunk phía sau đã đến được server và kích hoạt ACK trùng lặp). Client gửi lại ngay chunk `base` mà không cần đợi hết hạn RTO, đồng thời đặt lại `rto_ms = 200 ms` và gia hạn bộ hẹn giờ.
   - **Trường hợp ACK cũ (`ack.seq < base`):** Bỏ qua.

5. **Xử lý Timeout RTO:**
   Nếu `timer_running && now_ms() >= timer_deadline`:
   - Tăng `retx_timeout++`.
   - Đọc và truyền lại chunk `base` qua `send_chunk()`.
   - Áp dụng thuật toán nhân đôi thời gian chờ (Exponential Backoff): `rto_ms = min(rto_ms * 2, RTO_MAX_MS)`.
   - Gia hạn lại bộ hẹn giờ: `timer_deadline = now_ms() + rto_ms`.

6. **Xử lý Persist Timer (Zero-Window Probe):**
   Nếu `persist_deadline > 0 && now_ms() >= persist_deadline`:
   - Tăng `zero_window_probes++`.
   - Gửi khung `T_PROBE` lên Server để hỏi trạng thái cửa sổ.
   - Đặt lại thời hạn thăm dò kế tiếp sau 200 ms.

#### 5. Kết thúc & Đối chiếu toàn vẹn MD5
- Khi `base == total_chunks`: Client gửi khung `T_FEND` với `seq = total_chunks`.
- Chờ khung `T_FMD5` từ Server trong tối đa 5 giây.
- So sánh chuỗi MD5 server trả về với mã MD5 client đã tự tính trước đó:
  - Nếu trùng khớp: In `Check: Match`.
  - Nếu sai lệch: In `Check: Mismatch`.
- Tính thời gian truyền `Elapsed` và thông lượng `Throughput` (MB/s).
- In toàn bộ bảng thống kê truyền tin chi tiết.

---

## 5. Cơ chế tin cậy & Giải thuật then chốt

### 5.1. Bảng tóm tắt các tham số giao thức (`proto.h`)
| Tên tham số | Giá trị | Ý nghĩa |
| :--- | :---: | :--- |
| `CHUNK_SIZE` | 4096 bytes | Kích thước dữ liệu chuẩn của một chunk |
| `HDR_LEN` | 16 bytes | Độ dài tiêu đề khung tin cố định |
| `MAX_PAYLOAD`| 4608 bytes | Kích thước tối đa của payload một khung tin |
| `MAX_INFLIGHT`| 256 chunks | Giới hạn số chunk tối đa được phép đang bay chưa có ACK |
| `RTO_INIT_MS`| 200 ms | Thời gian timeout truyền lại ban đầu |
| `RTO_MAX_MS` | 3000 ms | Thời gian timeout truyền lại tối đa sau khi nhân đôi |
| `PERSIST_MS` | 200 ms | Chu kỳ gửi khung `T_PROBE` khi cửa sổ bằng 0 |
| `IDLE_MS` | 30000 ms | Thời gian tối đa server chờ client trước khi hủy phiên |

### 5.2. Bốn quan hệ bất biến cần đảm bảo (Invariants)
1. **Số lần truyền lại của Client $\ge$ tổng số lỗi giả lập (`dropped` + `corrupted`):** Mọi gói bị bỏ rơi hoặc hỏng đều phải được phát hiện và gửi lại thành công.
2. **Số khung `bad CRC` trên Server $\equiv$ số khung `corrupted` trên Client:** Server phát hiện chính xác 100% các byte bị làm hỏng sau khi đóng gói.
3. **Chỉ số `outside window` trên Server luôn bằng $0$:** Client kiểm soát chặt chẽ điều kiện `next < edge`, tuyệt đối không bao giờ gửi vượt quá cửa sổ nhận mà server công bố.
4. **Mức chiếm dụng đỉnh `peak` của bộ đệm Server $\le$ `BufferChunks`:** Bộ đệm mảng vòng không bao giờ bị tràn.

---

## 6. Bộ câu hỏi phản biện bảo vệ bài tập (VIVA / Q&A)

### Câu 1: Tại sao cả hai đầu Client và Server bắt buộc phải kích hoạt cờ `TCP_NODELAY`?
**Trả lời:**
Theo mặc định, giao thức TCP kích hoạt thuật toán Nagle (`Nagle's Algorithm`). Thuật toán này gom các gói tin nhỏ (nhỏ hơn MSS) lại trong bộ đệm và chỉ gửi đi khi đã nhận được ACK của gói tin trước hoặc khi bộ đệm gom đủ một gói lớn.
Trong bài tập này, các khung `T_ACK` và `T_PROBE` có kích thước rất nhỏ (chỉ đúng 16 byte header, không có payload). Nếu bật Nagle, các gói ACK sẽ bị giữ lại từ 40ms đến 200ms để chờ gom gói, làm tê liệt tốc độ trượt của cửa sổ truyền và khiến RTO của client bị timeout giả tạo. Việc đặt `setsockopt(..., IPPROTO_TCP, TCP_NODELAY, &opt, ...)` giúp loại bỏ thuật toán Nagle, đảm bảo các khung ACK nhỏ được đẩy đi ngay lập tức.

---

### Câu 2: Khi nhận một khung tin có CRC32 bị sai, tại sao Server không ngắt kết nối ngay mà vẫn phải đọc hết payload rồi mới loại bỏ?
**Trả lời:**
TCP là giao thức hướng luồng byte (`Byte-stream`), không phân tách ranh giới bản tin (`Message Boundaries`). Khi Client gửi liên tiếp các khung tin, dữ liệu nằm nối tiếp nhau trên cùng một luồng byte.
Hàm `recv_frame()` đọc 16 byte header trước và biết được chiều dài payload là `len` byte. Nếu thấy CRC32 sai mà không đọc `len` byte payload ra khỏi socket, thì ở lần gọi `recv_frame()` tiếp theo, hàm sẽ đọc nhầm dữ liệu payload của khung cũ làm header của khung mới $\rightarrow$ toàn bộ luồng byte bị mất đồng bộ ranh giới và giao thức sụp đổ hoàn toàn.
Do đó, Server **bắt buộc phải đọc trọn vẹn `len` byte payload** ra khỏi socket để luồng byte được xả sạch, đưa con trỏ đọc đến đúng vị trí bắt đầu của khung tin tiếp theo rồi mới âm thầm hủy khung lỗi.

---

### Câu 3: Làm thế nào chương trình đảm bảo dung lượng RAM là $O(1)$ ở Client và $O(B)$ ở Server khi truyền file 100GB?
**Trả lời:**
- **Ở Client:**
  - Client không bao giờ dùng `malloc()` một mảng lớn để chứa toàn bộ file.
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
