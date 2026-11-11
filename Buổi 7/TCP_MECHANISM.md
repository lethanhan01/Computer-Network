# TÀI LIỆU PHÂN TÍCH KIẾN TRÚC & CƠ CHẾ TCP HỆ THỐNG
## Phân tích Chuyên sâu Cơ chế TCP Hai Tầng (Dual-Layer) và Đối sánh Mô hình Doug Lea Classic Reactor Pattern

---

## MỤC LỤC

1. [TỔNG QUAN KIẾN TRÚC TCP HAI TẦNG (DUAL-LAYER TCP ARCHITECTURE)](#1-tổng-quan-kiến-trúc-tcp-hai-tầng-dual-layer-tcp-architecture)
   - [1.1. Bối cảnh kỹ thuật & Nghịch lý "TCP trên nền TCP"](#11-bối-cảnh-kỹ-thuật--nghịch-lý-tcp-trên-nền-tcp)
   - [1.2. Mô hình phân tầng: Tầng 4 (OS Kernel) vs Tầng 7 (Application Emulation)](#12-mô-hình-phân-tầng-tầng-4-os-kernel-vs-tầng-7-application-emulation)
   - [1.3. Bảng đối chiếu 1-1 giữa TCP Chuẩn (RFC) và Hệ thống Buổi 7](#13-bảng-đối-chiếu-1-1-giữa-tcp-chuẩn-rfc-và-hệ-thống-buổi-7)
2. [CƠ CHẾ TẦNG 4: HẠ TẦNG TCP SOCKET CỦA HỆ ĐIỀU HÀNH](#2-cơ-chế-tầng-4-hạ-tầng-tcp-socket-của-hệ-điều-hành)
   - [2.1. Bản chất Byte-Stream & Kỹ thuật Framing đóng gói](#21-bản-chất-byte-stream--kỹ-thuật-framing-đóng-gói)
   - [2.2. Xử lý triệt để Partial Read & Partial Write (`send_all`, `recv_all`)](#22-xử-lý-triệt-để-partial-read--partial-write-send_all-recv_all)
   - [2.3. Vô hiệu hóa Nagle Algorithm bằng `TCP_NODELAY` (RFC 896)](#23-vô-hiệu-hóa-nagle-algorithm-bằng-tcp_nodelay-rfc-896)
   - [2.4. Đa ghép kênh I/O bất đồng bộ bằng `poll()` (Timeout vs Sleep)](#24-đa-ghép-kênh-io-bất-đồng-bộ-bằng-poll-timeout-vs-sleep)
   - [2.5. Vòng đời tiến trình & Thu dọn Zombie (`fork`, `SIGPIPE`, `SIGCHLD`)](#25-vòng-đời-tiến-trình--thu-dọn-zombie-fork-sigpipe-sigchld)
3. [CƠ CHẾ TẦNG 7: ĐIỀU KHIỂN LUỒNG & BỘ ĐỆM VÒNG (FLOW CONTROL)](#3-cơ-chế-tầng-7-điều-khiển-luồng--bộ-đệm-vòng-flow-control)
   - [3.1. Thiết kế Bộ đệm nhận mảng vòng $O(B)$ RAM tại Server](#31-thiết-kế-bộ-đệm-nhận-mảng-vòng-ob-ram-tại-server)
   - [3.2. Cửa sổ công bố (Advertised Window) và Công thức tính `wnd`](#32-cửa-sổ-công-bố-advertised-window-và-công-thức-tính-wnd)
   - [3.3. Giải quyết bài toán Quấn vòng chỉ số (Index Wrap-Around)](#33-giải-quyết-bài-toán-quấn-vòng-chỉ-số-index-wrap-around)
   - [3.4. Xử lý gói đến lệch thứ tự (Out-of-Order Handling)](#34-xử-lý-gói-đến-lệch-thứ-tự-out-of-order-handling)
4. [CƠ CHẾ TẦNG 7: ĐỘ TIN CẬY & PHỤC HỒI MẤT MÁT (RELIABILITY & ARQ)](#4-cơ-chế-tầng-7-độ-tin-cậy--phục-hồi-mất-mát-reliability--arq)
   - [4.1. Cửa sổ trượt phía gửi (Client Sliding Window)](#41-cửa-sổ-trượt-phía-gửi-client-sliding-window)
   - [4.2. Xác nhận tích lũy (Cumulative ACK) & Duplicate ACKs](#42-xác-nhận-tích-lũy-cumulative-ack--duplicate-acks)
   - [4.3. Truyền lại nhanh (Fast Retransmit - RFC 5681)](#43-truyền-lại-nhanh-fast-retransmit---rfc-5681)
   - [4.4. Bộ hẹn giờ RTO & Cơ chế nhân đôi thời gian (Exponential Backoff)](#44-bộ-hẹn-giờ-rto--cơ-chế-nhân-đôi-thời-gian-exponential-backoff)
   - [4.5. Cơ chế thăm dò Zero-Window & Persist Timer (RFC 1122)](#45-cơ-chế-thăm-dò-zero-window--persist-timer-rfc-1122)
   - [4.6. Kiểm tra toàn vẹn kép: CRC32 từng khung và MD5 toàn cục tệp tin](#46-kiểm-tra-toàn-vẹn-kép-crc32-từng-khung-và-md5-toàn-cục-tệp-tin)
5. [NĂM KỊCH BẢN THỰC THI BIÊN CHUYÊN SÂU (MERMAID & TRACE TABLE)](#5-năm-kịch-bản-thực-thi-biên-chuyên-sâu-mermaid--trace-table)
   - [5.1. Kịch bản 1: Mất gói giữa chừng & Fast Retransmit (3 Dup ACKs) vs Timeout](#51-kịch-bản-1-mất-gói-giữa-chừng--fast-retransmit-3-dup-acks-vs-timeout)
   - [5.2. Kịch bản 2: Tắc nghẽn bộ đệm Server (Zero-Window) & Thoát Deadlock qua Persist Timer](#52-kịch-bản-2-tắc-nghẽn-bộ-đệm-server-zero-window--thoát-deadlock-qua-persist-timer)
   - [5.3. Kịch bản 3: Gói đến lệch thứ tự (Out-of-Order) & Quấn vòng Circular Buffer](#53-kịch-bản-3-gói-đến-lệch-thứ-tự-out-of-order--quấn-vòng-circular-buffer)
   - [5.4. Kịch bản 4: Hỏng dữ liệu Payload (CRC32 Error) & Kỹ thuật Xả cạn (Draining Payload)](#54-kịch-bản-4-hỏng-dữ-liệu-payload-crc32-error--kỹ-thuật-xả-cạn-draining-payload)
   - [5.5. Kịch bản 5: Client đứt kết nối đột ngột & Quy trình Rollback Unlink / SIGCHLD](#55-kịch-bản-5-client-đứt-kết-nối-đột-ngột--quy-trình-rollback-unlink--sigchld)
6. [SO SÁNH CHUYÊN SÂU VỚI DOUG LEA CLASSIC REACTOR PATTERN](#6-so-sánh-chuyên-sâu-với-doug-lea-classic-reactor-pattern)
   - [6.1. Giới thiệu Bài báo Kinh điển của Doug Lea ("Scalable IO in Java")](#61-giới-thiệu-bài-báo-kinh-điển-của-doug-lea-scalable-io-in-java)
   - [6.2. Phân tích Ba Biến Thể Reactor của Doug Lea](#62-phân-tích-ba-biến-thể-reactor-của-doug-lea)
   - [6.3. Sơ đồ Kiến trúc So sánh Trực quan (Mermaid Architecture)](#63-sơ-đồ-kiến-trúc-so-sánh-trực-quan-mermaid-architecture)
   - [6.4. Ma trận Đánh giá Kỹ thuật (Trade-off Matrix)](#64-ma-trận-đánh-giá-kỹ-thuật-trade-off-matrix)
   - [6.5. Đoạn mã Khung C (Skeleton C Code) minh họa Refactor sang Reactor](#65-đoạn-mã-khung-c-skeleton-c-code-minh-họa-refactor-sang-reactor)
7. [HỆ THỐNG GIẢ LẬP LỖI MẠNG (FAULT INJECTION PIPELINE)](#7-hệ-thống-giả-lập-lỗi-mạng-fault-injection-pipeline)
   - [7.1. Nguyên lý can thiệp hạt giống ngẫu nhiên](#71-nguyên-lý-can-thiệp-hạt-giống-ngẫu-nhiên)
   - [7.2. Bốn quan hệ bất biến (Invariants) bảo chứng hệ thống](#72-bốn-quan-hệ-bất-biến-invariants-bảo-chứng-hệ-thống)
8. [TỔNG KẾT VÀ TÀI LIỆU THAM KHẢO CHUẨN MỰC](#8-tổng-kết-và-tài-liệu-tham-khảo-chuẩn-mực)
   - [8.1. Bảng tóm tắt các hằng số giao thức then chốt](#81-bảng-tóm-tắt-các-hằng-số-giao-thức-then-chốt)
   - [8.2. Danh mục Tiêu chuẩn RFC & Tài liệu Kinh điển](#82-danh-mục-tiêu-chuẩn-rfc--tài-liệu-kinh-điển)

---

## 1. TỔNG QUAN KIẾN TRÚC TCP HAI TẦNG (DUAL-LAYER TCP ARCHITECTURE)

### 1.1. Bối cảnh kỹ thuật & Nghịch lý "TCP trên nền TCP"
Trong bài thực hành Lập trình mạng Buổi 7 (HW7), hệ thống đặt ra một bài toán kỹ thuật đặc thù: **Xây dựng một cơ chế điều khiển luồng (Flow Control) và truyền tin cậy (Reliability / ARQ) ngay trên nền một kết nối TCP Stream đã có sẵn tính tin cậy.**

Tại sao lại cần cài đặt các cơ chế giống hệt TCP (Sliding Window, ACK tích lũy, Fast Retransmit, Retransmission Timer, Zero-Window Probing) khi mà ngăn xếp TCP của Hệ điều hành đã cung cấp sẵn những tính năng này?

Nghịch lý tưởng chừng như thừa thãi này xuất phát từ hai lý do kỹ thuật mang tính thực tiễn cao:
1. **Kiểm soát tuyệt đối tài nguyên bộ nhớ RAM ($O(1)$ và $O(B)$):**
   - Trong các ứng dụng truyền file thông thường (như HW6), dữ liệu thường được đọc toàn bộ vào bộ đệm RAM rồi mới đẩy ra socket (`send()`). Cách tiếp cận này sụp đổ ngay khi dung lượng tệp tin vượt quá RAM vật lý (ví dụ: file 10GB - 100GB).
   - Bộ đệm socket của HĐH (`SO_SNDBUF`, `SO_RCVBUF`) chỉ có dung lượng từ vài chục đến vài trăm KB. Nếu Client bơm dữ liệu liên tục bằng `send()`, dữ liệu sẽ bị ứ đọng không kiểm soát trong bộ nhớ nhân (Kernel memory).
   - Để đảm bảo Client duy trì mức tiêu thụ RAM **$O(1)$** (chỉ đọc từng chunk 4096 byte trực tiếp từ đĩa bằng `pread()`) và Server duy trì mức tiêu thụ RAM **$O(B)$** (chỉ cấp phát đúng $B$ ô đệm vòng độc lập với kích thước file), tầng ứng dụng bắt buộc phải tự điều phối tốc độ bơm dữ liệu thông qua cơ chế cửa sổ nhận công bố (`Advertised Window`).
2. **Kiểm thử khả năng phục hồi trong môi trường Loopback:**
   - Trong môi trường thực hành mạng nội bộ (máy ảo hoặc địa chỉ `127.0.0.1`), card mạng loopback có độ trễ bằng 0 và tỷ lệ mất gói hoàn toàn bằng 0%. Giao thức TCP bên dưới không bao giờ bị mất gói hay hỏng dữ liệu.
   - Để kiểm chứng thuật toán truyền tin cậy, ứng dụng phải tự xây dựng **Đường ống Giả lập lỗi (Fault Injection Pipeline)**: chủ động bỏ rơi gói (`Loss%`), đảo bit payload (`Corrupt%`), bỏ gửi ACK (`AckLoss%`), và giả lập độ trễ ghi đĩa (`DrainMs`). Khi đó, tầng ứng dụng phải tự chịu trách nhiệm phát hiện lỗi, yêu cầu truyền lại và phục hồi dữ liệu.

---

### 1.2. Mô hình phân tầng: Tầng 4 (OS Kernel) vs Tầng 7 (Application Emulation)

Kiến trúc hệ thống được phân tách thành hai tầng trách nhiệm rõ ràng:

```
+---------------------------------------------------------------------------------+
| TẦNG 7: GIAO THỨC ỨNG DỤNG TIN CẬY (HW7 Protocol - proto.h)                     |
|                                                                                 |
|  [Phía Client]                                  [Phía Server]                   |
|  - Con trỏ: base, next, edge                    - Con trỏ: expected, next_write |
|  - Cửa sổ trượt: next < edge                    - Bộ đệm vòng B ô (O(B) RAM)    |
|  - Fast Retransmit (3 Duplicate ACKs)           - Advertised Window (wnd)       |
|  - RTO Timer + Exponential Backoff              - Cumulative ACK phản hồi       |
|  - Zero-Window Persist Timer (T_PROBE)          - Dồn toa out-of-order          |
|  - Đọc trực tiếp đĩa pread() (O(1) RAM)         - Ghi đĩa tuần tự DrainMs       |
|  - Kiểm tra toàn vẹn mã băm MD5                 - Tính MD5 liên tục theo luồng  |
+---------------------------------------------------------------------------------+
                                       |
                     Giao thức Khung tin: Header 16B + Payload
                     Mã kiểm tra toàn vẹn khung tin: CRC-32
                                       |
                                       v
+---------------------------------------------------------------------------------+
| TẦNG 4: HẠ TẦNG TCP SOCKET HỆ ĐIỀU HÀNH (Linux Kernel TCP/IP Stack)              |
|                                                                                 |
|  - Kết nối hướng dòng byte liên tục (SOCK_STREAM, byte-stream semantics)        |
|  - Đảm bảo gửi/nhận đủ qua send_all() & recv_all() (chống Partial I/O)           |
|  - Vô hiệu hóa Nagle Algorithm: setsockopt(..., TCP_NODELAY, 1)                 |
|  - Đa ghép kênh I/O bất đồng bộ bằng poll(&pfd, 1, timeout)                     |
|  - Bảo vệ đứt kết nối: send(..., MSG_NOSIGNAL) chống tín hiệu SIGPIPE           |
|  - Kiến trúc Concurrent Server: fork() cho mỗi kết nối Client                   |
|  - Thu dọn tiến trình Zombie bất đồng bộ: sigaction(SIGCHLD, sigchld_handler)   |
+---------------------------------------------------------------------------------+
```

---

### 1.3. Bảng đối chiếu 1-1 giữa TCP Chuẩn (RFC) và Hệ thống Buổi 7

| Thành phần kỹ thuật | Giao thức TCP Tiêu chuẩn (RFC 793, RFC 5681, RFC 1122) | Hiện thực trong Hệ thống Buổi 7 (`proto.h`, `server.c`, `client.c`) |
| :--- | :--- | :--- |
| **Đơn vị đánh số tuần tự (`Sequence Number`)** | Đánh số theo từng **Byte dữ liệu** (`32-bit byte sequence number`). Mỗi byte trong dòng byte có 1 số thứ tự. | Đánh số theo từng **Khối dữ liệu cố định** (`h.seq`: chỉ số chunk $0, 1, 2, ...$, mỗi chunk chứa tối đa 4096 byte). |
| **Kích thước phân đoạn tối đa (`MSS`)** | Maximum Segment Size (MSS) phụ thuộc MTU mạng (thông thường là 1460 byte trên Ethernet). | `CHUNK_SIZE = 4096` byte (đúng bằng kích thước 1 trang bộ nhớ - Memory Page của Linux). |
| **Cửa sổ nhận công bố (`Receive Window`)** | Trường `Window Size` (16-bit trong TCP Header), đơn vị là **Byte**. Báo hiệu dung lượng bộ đệm nhận còn trống của HĐH. | Trường `h.wnd` (16-bit trong Application Header), đơn vị là **Số ô đệm Chunk còn trống** ($0 \le wnd \le B$). |
| **Mã kiểm tra toàn vẹn (`Checksum`)** | Internet Checksum 16-bit (phép cộng bù 1 - One's Complement Sum trên Header + Payload + Pseudo Header). | Thuật toán CRC-32 IEEE 802.3 đa thức 32-bit (`crc32_calc`) bảo vệ 12 byte đầu header ghép cùng `len` byte payload. |
| **Thuật toán Nagle (`Nagle's Algorithm`)** | Bật mặc định trong TCP stack (RFC 896): Gom các gói tin nhỏ hơn MSS chờ đủ gói hoặc chờ ACK trước khi gửi. | **Vô hiệu hóa hoàn toàn** thông qua tùy chọn socket `TCP_NODELAY = 1` để các gói ACK và PROBE được chuyển đi tức thì. |
| **Cơ chế xác nhận (`Acknowledgment`)** | Cumulative ACK: `ack_seq` chỉ ra byte tiếp theo bên nhận đang mong đợi. Hỗ trợ Delayed ACK (chờ tối đa 500ms). | Cumulative ACK: `h.seq` chỉ ra chunk tiếp theo Server cần nhận (`expected`). Phản hồi ACK ngay lập tức, không delay. |
| **Truyền lại nhanh (`Fast Retransmit`)** | RFC 5681: Khi nhận đủ 3 Duplicate ACKs liên tiếp, kích hoạt truyền lại phân đoạn bị thiếu mà không chờ RTO. | [client.c:L360-L368](./client.c#L360-L368): Khi `dup_ack_count == 3`, Client lập tức gọi `send_chunk(base)` và reset thời gian hẹn giờ RTO. |
| **Bộ hẹn giờ truyền lại (`RTO`) & Backoff** | RFC 6298: Tính toán Jacobson/Karn RTT ước lượng, nhân đôi RTO khi timeout (Exponential Backoff). | Khởi tạo `RTO_INIT_MS = 200ms`, giới hạn trần `RTO_MAX_MS = 3000ms`. Nhân đôi `rto_ms = min(rto_ms * 2, 3000)`. |
| **Thăm dò cửa sổ 0 (`Zero-Window Probing`)** | RFC 1122: Khi bên nhận công bố window = 0, bên gửi duy trì Persist Timer định kỳ gửi 1 byte thăm dò (Probe segment). | [client.c:L399-L408](./client.c#L399-L408): Chu kỳ `PERSIST_MS = 200ms`, gửi khung `T_PROBE` kích thích Server gửi lại `T_ACK` mang `wnd` mới nhất. |
| **Kiểm tra tính toàn vẹn phiên (`Integrity`)** | Không có cơ chế kiểm tra toàn bộ tệp ở tầng TCP (thuộc về tầng ứng dụng như TLS MAC hoặc File Hash). | Kết thúc phiên bằng khung `T_FEND`, Server tính MD5 stream và phản hồi `T_FMD5`, Client đối chiếu với `local_md5`. |

---

## 2. CƠ CHẾ TẦNG 4: HẠ TẦNG TCP SOCKET CỦA HỆ ĐIỀU HÀNH

### 2.1. Bản chất Byte-Stream & Kỹ thuật Framing đóng gói
Khác với UDP bảo toàn ranh giới thông điệp (Datagram boundaries), TCP là giao thức hướng dòng byte (**Byte-stream**). TCP xem dữ liệu như một dòng các byte vô tận, không có khái niệm "bắt đầu gói" hay "kết thúc gói". Hệ điều hành có toàn quyền phân đoạn, gộp nhiều lần gọi `send()` thành một phân đoạn mạng, hoặc chia một lần `send()` lớn thành nhiều gói nhỏ tùy thuộc vào MTU và bộ đệm tầng transport.

Nếu tầng ứng dụng không có cơ chế **Đóng khung thông điệp (Application-Level Framing)**, hiện tượng dính gói (*packet sticking / coalescing*) hoặc xé gói (*packet fragmentation*) sẽ làm cho bên nhận không thể phân biệt ranh giới giữa các thông điệp.

Hệ thống Buổi 7 giải quyết triệt để vấn đề này bằng việc thiết kế cấu trúc khung tin chuẩn hóa có độ dài Header cố định 16 byte ([proto.h:L41-L47](./proto.h#L41-L47)):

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

- **Quy tắc giải mã khung tin an toàn:**
  1. Đọc đúng **16 byte header cố định**. Vì header có kích thước cố định, bên nhận luôn biết chính xác cần đọc bao nhiêu byte từ dòng byte TCP.
  2. Trích xuất trường `len` từ header (4 byte). Trường này cho biết chính xác kích thước của phần payload đi liền phía sau ($0 \le len \le 4608$).
  3. Đọc tiếp chính xác `len` byte payload ra khỏi socket.
  4. Tính toán và so sánh mã `crc32` để xác thực toàn vẹn khung tin.

---

### 2.2. Xử lý triệt để Partial Read & Partial Write (`send_all`, `recv_all`)

Trong lập trình Socket chuẩn POSIX, các system call `send()` và `recv()` trên TCP socket không bao giờ đảm bảo gửi hoặc nhận đủ số byte được yêu cầu trong một lần gọi duy nhất:
- `send(fd, buf, n, 0)` có thể chỉ gửi được $k < n$ byte nếu bộ đệm của kernel bị đầy (*Partial Write*).
- `recv(fd, buf, n, 0)` có thể chỉ trả về $m < n$ byte ngay khi có bất kỳ dữ liệu nào đến socket (*Partial Read*).

Để khắc phục hiện tượng này, [net.c](./net.c) triển khai hai hàm bao bọc chuẩn mực:

#### Hiện thực `send_all()` ([net.c:L13-L26](./net.c#L13-L26))
```c
ssize_t send_all(int fd, const void *buf, size_t n)
{
    size_t total = 0;
    const uint8_t *p = (const uint8_t *)buf;
    while (total < n) {
        ssize_t r = send(fd, p + total, n - total, MSG_NOSIGNAL);
        if (r <= 0) {
            if (r < 0 && errno == EINTR) continue;
            return -1;
        }
        total += (size_t)r;
    }
    return (ssize_t)total;
}
```
- **Xử lý `MSG_NOSIGNAL`:** Trong môi trường Unix/Linux, nếu tiến trình cố ghi vào một socket đã bị đối phương đóng (kết nối bị đứt), hệ điều hành sẽ phát tín hiệu `SIGPIPE`. Mặc định, tín hiệu này sẽ làm tiến trình **chết ngay lập tức (Crash)** mà không kịp dọn dẹp. Cờ `MSG_NOSIGNAL` chỉ thị cho kernel không phát tín hiệu `SIGPIPE`, mà thay vào đó trả về giá trị `-1` và gán `errno = EPIPE`, cho phép ứng dụng bắt lỗi an toàn và thực hiện thu hồi tài nguyên.
- **Xử lý `EINTR`:** Nếu system call bị ngắt bởi một tín hiệu hệ điều hành (ví dụ: `SIGCHLD`), vòng lặp tiếp tục chạy lại thay vì thoát lỗi.

#### Hiện thực `recv_all()` ([net.c:L31-L48](./net.c#L31-L48))
```c
ssize_t recv_all(int fd, void *buf, size_t n)
{
    size_t total = 0;
    uint8_t *p = (uint8_t *)buf;
    while (total < n) {
        ssize_t r = recv(fd, p + total, n - total, 0);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) {
            /* Doi phuong dong ket noi */
            return (total == 0) ? 0 : -1;
        }
        total += (size_t)r;
    }
    return (ssize_t)total;
}
```
- **Xử lý Đóng kết nối (EOF detection):**
  - Khi `recv()` trả về `0`, đó là tín hiệu phía đối diện đã đóng kết nối (gửi gói `FIN`).
  - Nếu `total == 0`: Phía đối diện đóng kết nối đúng ngay ranh giới giữa hai khung tin $\rightarrow$ Trả về `0` (báo hiệu đóng kết nối bình thường, `RF_EOF`).
  - Nếu `0 < total < n`: Phía đối diện đóng kết nối khi khung tin mới nhận dở một phần $\rightarrow$ Kết nối bị đứt gãy giữa chừng $\rightarrow$ Trả về `-1` (báo lỗi bất thường, `RF_ERR`).

---

### 2.3. Vô hiệu hóa Nagle Algorithm bằng `TCP_NODELAY` (RFC 896)

Theo mặc định, ngăn xếp TCP của mọi hệ điều hành hiện đại đều kích hoạt **Thuật toán Nagle** (RFC 896). Mục đích của Nagle là ngăn ngừa tình trạng "nghẽn mạng do gói tin nhỏ" (Small-packet problem): nếu ứng dụng gọi `send()` với dữ liệu nhỏ hơn kích thước MSS, kernel sẽ giữ gói tin lại trong bộ đệm và chỉ đẩy đi khi:
1. Bộ đệm tích lũy đủ dữ liệu bằng kích thước 1 MSS.
2. Hoặc nhận được gói tin ACK xác nhận cho phân đoạn đã gửi trước đó.

#### Tác hại nghiêm trọng của Nagle trong Hệ thống Buổi 7:
Trong giao thức Buổi 7, các khung tin điều khiển `T_ACK` và `T_PROBE` có kích thước cực kỳ nhỏ: **chỉ đúng 16 byte Header, không có Payload** ($16 < MSS = 1460$).
Nếu Nagle được bật:
- Khi Server nhận được một chunk, Server gửi khung `T_ACK` 16 byte. Kernel của Server sẽ giữ 16 byte này lại, chờ đợi kết hợp với các gói sau hoặc chờ ACK từ Client.
- Hậu quả: Khung `T_ACK` bị trì hoãn trên dây mạng từ **40ms đến 200ms**.
- Cửa sổ trượt của Client bị khựng lại, Client không nhận được ACK kịp thời $\rightarrow$ Bộ hẹn giờ RTO (mặc định 200ms) của Client bị hết hạn liên tục một cách sai lệch (False Timeout) $\rightarrow$ Tốc độ truyền tệp giảm sút nghiêm trọng.

Do đó, cả Server ([server.c:L514-L515](./server.c#L514-L515)) và Client ([client.c:L524-L525](./client.c#L524-L525)) bắt buộc phải cấu hình:
```c
int nodelay = 1;
setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
```
Tùy chọn này tắt hoàn toàn thuật toán Nagle, yêu cầu kernel đẩy ngay lập tức mọi khung tin (kể cả khung 16 byte) ra cáp mạng mà không có bất kỳ độ trễ nào.

---

### 2.4. Đa ghép kênh I/O bất đồng bộ bằng `poll()` (Timeout vs Sleep)

Trong quá trình nhận tệp, Server phải hỗ trợ tham số `DrainMs` (giả lập tốc độ ghi đĩa chậm: sau khi ghi 1 chunk xuống tệp, Server phải chờ ít nhất `DrainMs` mili giây mới được ghi chunk tiếp theo).

> [!CAUTION]
> **Cấm tuyệt đối dùng `sleep()` hoặc `usleep()` để tạo độ trễ ghi đĩa!**

- **Hậu quả nếu dùng `sleep(drain_ms)`:**
  Hàm `sleep()` làm phong bế (block) toàn bộ luồng thực thi của tiến trình con. Trong thời gian tiến trình con "ngủ", nó hoàn toàn không thể đọc dữ liệu từ socket. Các khung tin `T_DATA`, khung thăm dò `T_PROBE` gửi từ Client sẽ bị dồn ứ trong hàng đợi kernel. Server không thể gửi phản hồi ACK $\rightarrow$ Client bị timeout, gửi lại vô ích hoặc rơi vào tình trạng deadlock cửa sổ nhận.
- **Giải pháp Đa ghép kênh I/O qua `poll()` ([server.c:L176-L186](./server.c#L176-L186)):**
  Server sử dụng hàm `poll(&pfd, 1, poll_timeout)` để kết hợp giữa việc **chờ sự kiện I/O mạng** và **chờ hết thời gian trễ ghi đĩa**:
  ```c
  int poll_timeout = 0;
  long long now = now_ms();
  if (next_write < expected) {
      if (now < next_drain_time) {
          poll_timeout = (int)(next_drain_time - now);
      } else {
          poll_timeout = 0;
      }
  } else {
      long long idle = now - last_activity;
      if (idle >= IDLE_MS) { /* Timeout 30 giay khong co du lieu */ }
      poll_timeout = (int)(IDLE_MS - idle);
  }

  struct pollfd pfd;
  pfd.fd = sock;
  pfd.events = POLLIN;
  int pr = poll(&pfd, 1, poll_timeout);
  ```
  - **Trường hợp 1:** Nếu có khung tin từ Client đến socket trước khi hết thời gian `poll_timeout`, `poll()` lập tức trả về giá trị dương ($pr > 0$). Server được đánh thức ngay lập tức để đọc khung tin, lưu vào bộ đệm và gửi ACK phản hồi tức thì cho Client.
  - **Trường hợp 2:** Nếu không có dữ liệu nào đến và hết thời gian chờ ghi đĩa (`pr == 0`), Server chuyển sang bước tiếp theo để ghi chunk `next_write` xuống đĩa và mở rộng cửa sổ nhận.

Nhờ cơ chế này, Server vừa đảm bảo độ trễ ghi đĩa theo đúng yêu cầu thử nghiệm, vừa duy trì tính sẵn sàng tiếp nhận và xác nhận dữ liệu mạng liên tục.

---

### 2.5. Vòng đời tiến trình & Thu dọn Zombie (`fork`, `SIGPIPE`, `SIGCHLD`)

Server được thiết kế theo mô hình **Đa tiến trình phục vụ đồng thời (Concurrent Process-per-Connection Server)**:
- Tiến trình cha ([server.c:L491-L536](./server.c#L491-L536)) chạy vòng lặp vô hạn gọi `accept()` để chấp nhận các kết nối mới.
- Mỗi khi có một Client kết nối thành công, tiến trình cha gọi `fork()`:
  - **Tiến trình con (`pid == 0`):** Đóng socket lắng nghe `close(listen_sock)`, khởi tạo seed ngẫu nhiên độc lập `srand(time(NULL) ^ getpid())`, bật `TCP_NODELAY` và gọi hàm `serve_client()` phục vụ riêng biệt Client đó. Khi Client ngắt kết nối, tiến trình con đóng socket kết nối `close(conn_sock)` và gọi `exit(0)`.
  - **Tiến trình cha (`pid > 0`):** Đóng socket kết nối `close(conn_sock)` để không giữ bản sao tham chiếu của file descriptor, và quay lại tiếp tục chờ client tiếp theo ở lệnh `accept()`.

#### Cơ chế triệt tiêu 100% Tiến trình ma (Zombie/Defunct Process):
Khi một tiến trình con kết thúc qua `exit(0)`, kernel giữ lại mục thông tin của nó trong bảng tiến trình (Process Table) cho đến khi tiến trình cha đọc mã trạng thái thoát qua lệnh gọi `waitpid()`. Nếu tiến trình cha bận chờ ở `accept()` mà không thu gom, các tiến trình con sẽ trở thành **Zombie**, làm cạn kiệt bảng định danh tiến trình (PID table) của hệ thống.

Hệ thống Buổi 7 thiết lập bộ xử lý tín hiệu bất đồng bộ `SIGCHLD` chuẩn mực ([server.c:L33-L40](./server.c#L33-L40)):
```c
static void sigchld_handler(int sig)
{
    (void)sig;
    int saved_errno = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved_errno;
}
```
1. **Sử dụng vòng lặp `while` thay vì `if`:** Trong Linux, tín hiệu `SIGCHLD` là tín hiệu chuẩn không có hàng đợi (Non-realtime signal). Nếu nhiều tiến trình con kết thúc gần như cùng một thời điểm, kernel chỉ gửi đúng 1 tín hiệu `SIGCHLD`. Vòng lặp `while` với cờ `WNOHANG` bảo đảm thu gom sạch sẽ tất cả các tiến trình con đã chết trong một lần ngắt.
2. **Cờ `WNOHANG`:** Đảm bảo `waitpid()` không bao giờ làm phong bế tiến trình cha nếu không còn con nào cần thu dọn.
3. **Bảo toàn `errno` (Async-Signal-Safety):** Biến `errno` là biến toàn cục theo luồng. Nếu hàm xử lý tín hiệu làm thay đổi `errno` khi tiến trình cha đang gọi dở một system call khác, tiến trình cha sẽ bị lỗi sai lệch. Việc lưu `saved_errno` và khôi phục trước khi thoát hàm bảo đảm tính an toàn tuyệt đối.
4. **Cờ `SA_RESTART` ([server.c:L451](./server.c#L451)):** Yêu cầu hệ điều hành tự động chạy lại lệnh gọi `accept()` nếu nó bị ngắt ngang bởi tín hiệu `SIGCHLD`, ngăn ngừa việc `accept()` bị lỗi `EINTR` vô lý.

---

## 3. CƠ CHẾ TẦNG 7: ĐIỀU KHIỂN LUỒNG & BỘ ĐỆM VÒNG (FLOW CONTROL)

### 3.1. Thiết kế Bộ đệm nhận mảng vòng $O(B)$ RAM tại Server

Nhằm phục vụ việc truyền tệp lớn tùy ý mà không làm tràn bộ nhớ, Server chỉ cấp phát một mảng gồm $B = \text{BufferChunks}$ ô nhớ (`chunk_slot_t`):

```c
typedef struct {
    uint8_t  data[CHUNK_SIZE]; /* Dữ liệu nhị phân tối đa 4096 byte */
    uint32_t len;              /* Số byte thực tế (chunk cuối cùng có thể < 4096) */
    uint32_t seq;              /* Chỉ số chunk tuần tự thực tế đang lưu tại ô này */
    int      present;          /* Cờ trạng thái: 1 = có dữ liệu, 0 = ô trống */
} chunk_slot_t;
```

Mảng này được khởi tạo động qua `calloc(B, sizeof(chunk_slot_t))` ([server.c:L133](./server.c#L133)). Kích thước bộ nhớ RAM Server sử dụng bị chặn cố định ở mức:
$$\text{Memory}_{\text{Server}} = B \times \text{sizeof}(\text{chunk\_slot\_t}) \approx B \times 4108 \text{ Bytes} = O(B)$$
Con số này hoàn toàn độc lập với việc tệp tin được truyền có dung lượng 10 MB, 1 GB hay 100 GB.

---

### 3.2. Cửa sổ công bố (Advertised Window) và Công thức tính `wnd`

Server quản lý bộ đệm thông qua hai chỉ số nguyên không âm 32-bit:
- `next_write`: Chỉ số chunk nhỏ nhất hiện đang chờ để ghi xuống đĩa. Tất cả các chunk có số thứ tự $< next\_write$ đều đã được ghi hoàn tất vào đĩa và giải phóng ô đệm tương ứng.
- `expected`: Chỉ số chunk nhỏ nhất mà Server **chưa nhận được**. Tất cả các chunk có số thứ tự $< expected$ đều đã được nhận trọn vẹn và hợp lệ trong bộ đệm.

```
       [ĐÃ GHI ĐĨA]        |          BỘ ĐỆM NHẬN HIỆN TẠI (B slots)           | [NGOÀI CỬA SỔ]
... | k-2 | k-1 |          | k (chờ ghi) | k+1 (đã nhận) | k+2 (trống) | k+3 |
                           ^                             ^                   ^
                           |                             |                   |
                       next_write                     expected         next_write + B
                           | <--- Đang lưu trong RAM ---> |
                           | <------------- wnd còn trống = 2 -------------> |
```

#### Công thức tính toán Cửa sổ Nhận (`wnd`):
Số lượng ô đệm còn trống mà Server có thể tiếp nhận được xác định chính xác theo công thức:
$$\text{wnd} = \text{next\_write} + B - \text{expected}$$

- Khi bộ đệm trống hoàn toàn (`expected == next_write`): $\text{wnd} = B$.
- Khi bộ đệm bị lấp đầy hoàn toàn nhưng chưa kịp ghi đĩa (`expected == next_write + B`): $\text{wnd} = 0$ (Hiện tượng **Zero-Window**).
- Giá trị `wnd` này được Server đóng gói vào trường `h.wnd` của mỗi khung `T_ACK` gửi về cho Client ([server.c:L242-L249](./server.c#L242-L249)) để điều tiết tốc độ phát dữ liệu của Client.

---

### 3.3. Giải quyết bài toán Quấn vòng chỉ số (Index Wrap-Around)

Do bộ đệm chỉ có $B$ ô nhưng số lượng chunk của tệp tin có thể lên tới hàng triệu ($0, 1, 2, ..., N$), vị trí lưu trữ của một chunk $s$ trong mảng bộ đệm được xác định qua phép toán lấy số dư:
$$\text{index} = s \pmod B$$

#### Nguy cơ xảy ra xung đột dữ liệu cũ - mới (Wrap-Around Conflict):
Vị trí `index` sẽ được tái sử dụng tuần hoàn cho các chunk $s, s+B, s+2B, ...$.
Giả sử chunk $s$ đã được nhận và ghi đĩa xong. Sau đó hệ thống truyền đến chunk $s+B$ và lưu vào ô này. Nếu trên mạng có một gói tin trễ hoặc gói truyền lại cũ của chunk $s$ bất ngờ bay tới:
- Nếu chỉ kiểm tra `slot->present`, Server có thể nhầm lẫn gói tin cũ $s$ với gói tin mới $s+B$, dẫn đến ghi đè làm sai lệch dữ liệu!

#### Giải pháp trong mã nguồn Buổi 7:
Trong cấu trúc `chunk_slot_t`, trường `seq` được lưu trữ tường minh. Server kiểm tra kết hợp ([server.c:L226-L230](./server.c#L226-L230)):
```c
chunk_slot_t *slot = &slots[s % B];
if (!slot->present || slot->seq != s) {
    memcpy(slot->data, payload, h.len);
    slot->len = h.len;
    slot->seq = s;
    slot->present = 1;
}
```
Nhờ điều kiện `slot->seq != s`, Server triệt tiêu hoàn toàn nguy cơ quấn vòng chỉ số và bảo đảm tính toàn vẹn tuyệt đối cho từng slot.

---

### 3.4. Xử lý gói đến lệch thứ tự (Out-of-Order Handling)

Trong môi trường mạng thực tế, các gói tin có thể đi theo các tuyến đường khác nhau hoặc bị mất mát khiến các gói đến Server không theo đúng thứ tự tuần tự.

Khi Server nhận được một khung `T_DATA` mang chỉ số $s$:
1. **Nếu $s < expected$:** Đây là gói tin cũ hoặc gói tin trùng lặp mà Server đã nhận và đã ghi nhận trước đó $\rightarrow$ Server tăng biến đếm trùng lặp `dups++`, không lưu lại dữ liệu, nhưng **vẫn gửi lại ACK** với `seq = expected` để Client cập nhật trạng thái.
2. **Nếu $s \ge next\_write + B$:** Gói tin nằm ngoài cửa sổ nhận hiện tại $\rightarrow$ Server tăng biến đếm vi phạm `outside_window++` và loại bỏ gói. (Trong vận hành chuẩn, biến này luôn bằng 0).
3. **Nếu $expected < s < next\_write + B$ (Gói đến lệch thứ tự):**
   - Server tăng biến đếm `out_of_order++`.
   - Lưu chunk $s$ vào vị trí `slots[s % B]`, đánh dấu `present = 1`.
   - **Chỉ số `expected` giữ nguyên không đổi**, vì Server vẫn đang thiếu chunk `expected`.
   - Server gửi phản hồi `T_ACK` mang `seq = expected`. Đây chính là **Duplicate ACK** đóng vai trò kích hoạt Fast Retransmit ở phía Client!
4. **Khi chunk thiếu `expected` cuối cùng cũng đến:**
   - Server lưu chunk vào `slots[expected % B]`.
   - Kích hoạt vòng lặp dồn toa tuần tự ([server.c:L232-L237](./server.c#L232-L237)):
     ```c
     while (expected < total_chunks &&
            expected < next_write + B &&
            slots[expected % B].present &&
            slots[expected % B].seq == expected) {
         expected++;
     }
     ```
   - Nhờ vòng lặp này, chỉ số `expected` lập tức **nhảy vọt** qua toàn bộ các chunk liền kề đã nằm sẵn trong bộ đệm nhận, phản ánh chính xác trạng thái xác nhận tích lũy (Cumulative ACK).

---

## 4. CƠ CHẾ TẦNG 7: ĐỘ TIN CẬY & PHỤC HỒI MẤT MÁT (RELIABILITY & ARQ)

### 4.1. Cửa sổ trượt phía gửi (Client Sliding Window)

Client quản lý tiến trình gửi tệp tin bằng mô hình Cửa sổ trượt (Sliding Window) dựa trên 3 con trỏ cốt lõi:
- `base`: Chỉ số chunk nhỏ nhất đã được phát đi nhưng **chưa nhận được ACK xác nhận**. Mọi chunk $< base$ đã hoàn tất 100%.
- `next`: Chỉ số chunk tiếp theo chuẩn bị được đọc từ đĩa và gửi ra mạng.
- `edge`: Ranh giới trên cùng của cửa sổ gửi được phép, được tính toán động từ phản hồi của Server:
  $$\text{edge} = \text{ack.seq} + \text{ack.wnd}$$

```
                CỬA SỔ TRƯỢT PHÍA GỬI CỦA CLIENT
   [ĐÃ GỬI & ĐÃ NHẬN ACK] | [ĐANG BAY (IN-FLIGHT)] | [ĐƯỢC PHÉP BƠM] | [CHƯA ĐƯỢC PHÉP]
... | 0 | 1 | 2 |          | 3 | 4 | 5 |           | 6 | 7 |         | 8 | 9 | ...
                           ^                       ^                 ^
                           |                       |                 |
                         base                     next              edge
                           | <---- In-flight ----> |                 |
                           | <--------------- Cửa sổ cho phép ------> |
```

#### Điều kiện bơm dữ liệu nghiêm ngặt ([client.c:L287](./client.c#L287)):
Client chỉ được phép gửi thêm chunk mới khi thỏa mãn đồng thời cả 3 điều kiện:
$$\text{next} < \text{total\_chunks} \quad \land \quad \text{next} < \text{edge} \quad \land \quad \text{next} < \text{base} + \text{MAX\_INFLIGHT}$$
- `next < edge`: Tôn trọng tuyệt đối giới hạn bộ đệm của Server, ngăn ngừa tràn bộ đệm nhận.
- `next < base + MAX_INFLIGHT`: Giới hạn an toàn chống quá tải cho đường truyền mạng (tối đa 256 chunk đang bay chưa có ACK).

Khi gửi mỗi chunk, Client sử dụng system call `pread(fd, buf, len, offset)` đọc trực tiếp từ đĩa đúng 4096 byte rồi đẩy thẳng ra socket qua `send_all()`. Do đó, Client duy trì mức sử dụng RAM **$O(1)$** hoàn hảo.

---

### 4.2. Xác nhận tích lũy (Cumulative ACK) & Duplicate ACKs

Hệ thống Buổi 7 áp dụng cơ chế **Xác nhận tích lũy (Cumulative Acknowledgment)** chuẩn TCP:
- Khung `T_ACK` mang trường `seq = K` có ý nghĩa: *"Server đã nhận trọn vẹn và chính xác tất cả các chunk từ $0$ đến $K-1$. Chunk tiếp theo Server đang mong đợi là chunk $K$."*

Khi Client nhận được một khung `T_ACK` hợp lệ ([client.c:L347-L380](./client.c#L347-L380)):
1. **Trường hợp ACK mới (`ack.seq > base`):**
   - Toàn bộ các chunk trong khoảng từ `base` đến `ack.seq - 1` chính thức được giải phóng khỏi trạng thái chờ.
   - Cập nhật con trỏ cửa sổ: `base = ack.seq`.
   - Cập nhật ranh giới: `edge = ack.seq + ack.wnd`.
   - Khôi phục bộ đếm: `dup_ack_count = 0`.
   - Đặt lại thời gian timeout: `rto_ms = RTO_INIT_MS (200ms)`.
   - Nếu vẫn còn chunk đang bay (`base < next`), khởi động lại bộ hẹn giờ `timer_deadline = now + rto_ms`. Nếu đã xác nhận hết (`base == next`), dừng timer (`timer_running = 0`).
2. **Trường hợp ACK trùng lặp (Duplicate ACK - `ack.seq == base`):**
   - Server vẫn đang yêu cầu chunk `base`, điều này chứng tỏ chunk `base` đã bị mất hoặc bị hỏng, trong khi các chunk phía sau ($base+1, base+2, ...$) vẫn đến được Server.
   - Cập nhật lại ranh giới: `edge = ack.seq + ack.wnd`.
   - Tăng biến đếm: `dup_ack_count++`.

---

### 4.3. Truyền lại nhanh (Fast Retransmit - RFC 5681)

Trong các giao thức dừng-và-chờ cổ điển, khi một gói tin bị mất, bên gửi phải ngồi chờ hết khoảng thời gian RTO mới truyền lại, làm cho đường truyền mạng bị ngưng trệ vô ích.

Hệ thống Buổi 7 cài đặt cơ chế **Fast Retransmit** tuân thủ đặc tả RFC 5681:

```
Client                                                  Server
  |                                                       |
  |--- DATA 0 ------------------------------------------->| (Nhận 0)
  |                                                       |--- ACK 1, wnd=4 --->
  |--- DATA 1 (BỊ MẤT TRÊN MẠNG) --------X                |
  |                                                       |
  |--- DATA 2 ------------------------------------------->| (Nhận lệch thứ tự)
  |                                                       |--- ACK 1 (Dup 1) --->
  |--- DATA 3 ------------------------------------------->| (Nhận lệch thứ tự)
  |                                                       |--- ACK 1 (Dup 2) --->
  |--- DATA 4 ------------------------------------------->| (Nhận lệch thứ tự)
  |                                                       |--- ACK 1 (Dup 3) --->
  |                                                       |
  | [Client nhận đủ 3 Dup ACKs]                           |
  | ==> KÍCH HOẠT FAST RETRANSMIT DATA 1 LẬP TỨC!         |
  |--- DATA 1 (Gửi lại) --------------------------------->| (Nhận đủ, lấp khoảng trống)
  |                                                       |--- ACK 5, wnd=3 --->
```

- **Quy tắc 3 Dup ACKs ([client.c:L360-L368](./client.c#L360-L368)):**
  Tại sao phải chờ đủ 3 Duplicate ACKs mà không truyền lại ngay ở lần Dup ACK đầu tiên?
  Bởi vì 1 hoặc 2 gói đến lệch thứ tự tạm thời cũng có thể tạo ra 1 hoặc 2 Dup ACKs. Nhưng nếu có tới **3 Duplicate ACKs liên tiếp**, xác suất gói tin `base` bị thất lạc trên mạng là gần như 100%.
- **Hành động tức thời:**
  Client lập tức gọi `send_chunk(base)` phát lại chunk `base`, tăng biến thống kê `retx_fast++`, gia hạn lại bộ hẹn giờ `timer_deadline = now + rto_ms`. Cơ chế này loại bỏ hoàn toàn thời gian chết chờ timeout, duy trì thông lượng tối đa cho phiên truyền.

---

### 4.4. Bộ hẹn giờ RTO & Cơ chế nhân đôi thời gian (Exponential Backoff)

Nếu mạng bị mất gói nặng đến mức không thể nhận đủ 3 Duplicate ACKs (hoặc gói bị mất rơi đúng vào chunk cuối cùng của tệp tin), cơ chế phòng thủ cuối cùng là **Bộ hẹn giờ truyền lại quá hạn (Retransmission Timeout - RTO)**.

Cơ chế xử lý tại Client ([client.c:L388-L397](./client.c#L388-L397)):
1. Khi đồng hồ thời gian vượt quá hạn định (`now >= timer_deadline`):
   - Tăng biến đếm truyền lại do timeout: `retx_timeout++`.
   - Phát lại chunk bị tắc nghẽn ở đầu cửa sổ: `send_chunk(base)`.
2. **Thuật toán Exponential Backoff (RFC 6298):**
   - Mỗi lần timeout liên tiếp, thời gian chờ được nhân đôi:
     $$\text{rto\_ms} = \min(\text{rto\_ms} \times 2, \text{RTO\_MAX\_MS})$$
   - Với `RTO_INIT_MS = 200ms` và `RTO_MAX_MS = 3000ms`, các chu kỳ timeout sẽ giãn cách theo cấp số nhân: $200\text{ms} \rightarrow 400\text{ms} \rightarrow 800\text{ms} \rightarrow 1600\text{ms} \rightarrow 3000\text{ms}$.
   - **Ý nghĩa kỹ thuật:** Khi mạng bị nghẽn nghiêm trọng, việc tiếp tục bơm gói tin dồn dập sẽ làm mạng sụp đổ hoàn toàn. Thuật toán nhân đôi thời gian buộc Client phải "lùi bước" (back off), giảm tải lưu lượng để các thiết bị trung gian có thời gian giải tỏa hàng đợi.

---

### 4.5. Cơ chế thăm dò Zero-Window & Persist Timer (RFC 1122)

Khi Server xử lý chậm hoặc tốc độ ghi đĩa bị nghẽn (`DrainMs` lớn), toàn bộ $B$ ô nhớ trong bộ đệm nhận bị lấp kín. Server sẽ gửi về một khung `T_ACK` mang trường `wnd = 0`.
Khi Client nhận được `wnd = 0`, nó tính toán:
$$\text{edge} = \text{ack.seq} + 0 = \text{base}$$
Do điều kiện bơm dữ liệu yêu cầu `next < edge`, Client lập tức ngừng gửi mọi chunk mới để tránh làm tràn bộ đệm Server.

```
Client                                                  Server
  |                                                       |
  | (Bộ đệm Server đầy, gửi ACK wnd=0)                   |
  |<-- T_ACK(seq=4, wnd=0) -------------------------------|
  | [Client khóa cửa sổ, bật Persist Timer 200ms]         |
  |                                                       | (Server ghi xong đĩa, mở cửa sổ)
  |                                                       |--- T_ACK(seq=4, wnd=1) ---X (BỊ MẤT!)
  |                                                       |
  | [Deadlock: Client chờ Server, Server chờ Client!]     |
  |                                                       |
  | [Persist Timer hết hạn 200ms]                         |
  |--- T_PROBE ------------------------------------------>| (Kích thích Server)
  |<-- T_ACK(seq=4, wnd=1) -------------------------------| (Phản hồi wnd mới)
  | [Client mở lại cửa sổ, tiếp tục gửi DATA!]            |
```

#### Nguy cơ Deadlock (Kẹt chết vĩnh viễn):
Sau một khoảng thời gian, Server hoàn thành việc ghi một chunk xuống đĩa, giải phóng được 1 ô đệm trống. Server lập tức gửi một khung `T_ACK` mở cửa sổ mang `wnd = 1` cho Client.
**Điều gì xảy ra nếu khung `T_ACK` mở cửa sổ này bị mất trên đường truyền do `AckLoss%`?**
- Client không nhận được ACK mới nên vẫn đinh ninh `wnd = 0`, tiếp tục ngồi chờ.
- Server nghĩ mình đã thông báo mở cửa sổ rồi nên ngồi chờ Client gửi dữ liệu mới.
- Cả hai đầu chờ nhau mãi mãi $\rightarrow$ **Hệ thống rơi vào bế tắc (Deadlock) và treo vĩnh viễn!**

#### Giải pháp Persist Timer & Khung `T_PROBE` (RFC 1122):
Hệ thống giải quyết triệt để nguy cơ deadlock bằng **Persist Timer** ([client.c:L298-L304](./client.c#L298-L304)):
- Ngay khi phát hiện cửa sổ bị đóng (`edge <= base`), Client khởi động bộ hẹn giờ Persist Timer với chu kỳ `PERSIST_MS = 200ms`.
- Mỗi khi hết 200ms mà cửa sổ vẫn chưa mở, Client chủ động phát một khung tin thăm dò rỗng **`T_PROBE`** lên Server ([client.c:L399-L408](./client.c#L399-L408)).
- Khi Server nhận được `T_PROBE` ([server.c:L250-L258](./server.c#L250-L258)), Server buộc phải gửi ngay một khung `T_ACK` mang kích thước cửa sổ nhận hiện tại (`wnd`) về cho Client.
- Nhờ đó, nếu gói mở cửa sổ trước đó bị mất, Client sẽ nhanh chóng cập nhật lại trạng thái cửa sổ thực tế qua phản hồi của `T_PROBE` và lập tức thoát khỏi tình trạng deadlock.

---

### 4.6. Kiểm tra toàn vẹn kép: CRC32 từng khung và MD5 toàn cục tệp tin

Hệ thống thiết lập hàng rào bảo vệ tính toàn vẹn dữ liệu ở cả hai cấp độ:

1. **Cấp độ gói tin (Packet-level Integrity - CRC32):**
   - Mỗi khung tin đều được tính toán mã kiểm dư đa thức CRC-32 (IEEE 802.3) trên 12 byte đầu của Header nối tiếp với `len` byte Payload ([net.c:L68-L72](./net.c#L68-L72)).
   - Bất kỳ một bit nào bị biến đổi trên đường truyền mạng do nhiễu hoặc do giả lập lỗi (`Corrupt%`) đều bị phát hiện ngay lập tức ở hàm `recv_frame()` qua mã trả về `RF_CRC`.
2. **Cấp độ tệp tin (End-to-End File Integrity - MD5):**
   - Trước khi bắt đầu truyền, Client tính toán trước chuỗi băm MD5 toàn bộ tệp tin bằng hàm `md5_fd_hex()` đọc theo khối 64KB ([client.c:L204](./client.c#L204)) và lưu vào `local_md5`.
   - Tại Server, tiến trình duy trì ngữ cảnh băm dòng `md5_ctx`. Mỗi khi ghi một chunk xuống đĩa thành công, Server gọi `md5_update(md5_ctx, slot->data, slot->len)` ([server.c:L298](./server.c#L298)).
   - Khi hoàn tất nhận tệp, Server kết xuất chuỗi MD5 32 ký tự hex in hoa gửi về Client qua khung `T_FMD5`.
   - Client so sánh `local_md5` và MD5 của Server bằng `strcasecmp()`. Kết quả khớp 100% chứng minh toàn bộ quá trình chia khối, truyền lại, ghi đĩa tuần tự và xử lý lệch thứ tự hoạt động chính xác tuyệt đối.

---

## 5. NĂM KỊCH BẢN THỰC THI BIÊN CHUYÊN SÂU (MERMAID & TRACE TABLE)

### 5.1. Kịch bản 1: Mất gói giữa chừng & Fast Retransmit (3 Dup ACKs) vs Timeout

- **Giả định thông số:** Dung lượng tệp gồm 5 chunk ($0, 1, 2, 3, 4$). Kích thước bộ đệm nhận $B = 4$. Chunk 1 bị giả lập rớt gói (`Loss%`).

```mermaid
sequenceDiagram
    autonumber
    actor C as "Client (base, next, edge)"
    actor S as "Server (expected, next_write, wnd)"

    Note over C,S: Khởi tạo kết nối và Bắt tay ban đầu
    C->>S: T_FBEGIN [size, filename]
    S-->>C: T_ACK [seq=0, wnd=4] (base=0, edge=4)

    Note over C,S: Bơm dữ liệu ban đầu
    C->>S: DATA 0 [len=4096]
    S-->>C: T_ACK [seq=1, wnd=3] (Client: base=1, edge=5)
    Note over C: DATA 1 bị rớt giả lập (dropped)
    C->>S: DATA 2 [len=4096]
    Note over S: Nhận 2 lệch thứ tự, lưu slot 2. expected vẫn = 1
    S-->>C: T_ACK [seq=1, wnd=3] (Dup ACK 1)
    C->>S: DATA 3 [len=4096]
    Note over S: Nhận 3 lệch thứ tự, lưu slot 3. expected vẫn = 1
    S-->>C: T_ACK [seq=1, wnd=3] (Dup ACK 2)
    C->>S: DATA 4 [len=4096]
    Note over S: Nhận 4 lệch thứ tự, lưu slot 0. expected vẫn = 1
    S-->>C: T_ACK [seq=1, wnd=3] (Dup ACK 3)

    Note over C: Client nhận đủ 3 Dup ACKs cho seq=1<br/>Kích hoạt FAST RETRANSMIT lập tức!
    C->>S: DATA 1 (Truyền lại nhanh)
    Note over S: Nhận Chunk 1 lấp đầy khoảng trống!<br/>expected nhảy vọt từ 1 lên 5.<br/>Bộ đệm đầy, wnd = 0.
    S-->>C: T_ACK [seq=5, wnd=0] (Client: base=5, edge=5 - Đóng cửa sổ)
```

#### Bảng Trace Biến đổi Trạng thái từng bước qua Kịch bản 1:

| Bước | Hành động / Sự kiện | Trạng thái Client (`base`, `next`, `edge`, `dup_ack`) | Trạng thái Server (`expected`, `next_write`, `wnd`) | Cơ chế kỹ thuật tương ứng |
| :---: | :--- | :--- | :--- | :--- |
| **1** | Bắt tay ban đầu `T_FBEGIN` | `base=0, next=0, edge=4, dup=0` | `expected=0, next_write=0, wnd=4` | Thỏa thuận ban đầu $B=4$. |
| **2** | Client gửi Chunk 0 | `base=0, next=1, edge=4, dup=0` | Server nhận 0 $\rightarrow$ `expected=1, wnd=3` | Khung hợp lệ, tăng `expected`. |
| **3** | Client nhận ACK(1, 3) | `base=1, next=1, edge=5, dup=0` | (Đang chờ) | Cửa sổ trượt tịnh tiến `base=1`. |
| **4** | Client gửi Chunk 1 | `base=1, next=2, edge=5, dup=0` | (Không nhận được gì) | Chunk 1 bị rớt do `Loss%`. |
| **5** | Client gửi Chunk 2 | `base=1, next=3, edge=5, dup=0` | Nhận 2 $\rightarrow$ slot[2], `expected=1, wnd=3` | Nhận lệch thứ tự, gửi Dup ACK 1. |
| **6** | Client gửi Chunk 3 | `base=1, next=4, edge=5, dup=0` | Nhận 3 $\rightarrow$ slot[3], `expected=1, wnd=3` | Nhận lệch thứ tự, gửi Dup ACK 2. |
| **7** | Client gửi Chunk 4 | `base=1, next=5, edge=5, dup=0` | Nhận 4 $\rightarrow$ slot[0], `expected=1, wnd=3` | Nhận lệch thứ tự, gửi Dup ACK 3. |
| **8** | Client nhận đủ 3 Dup ACK | `dup_ack_count == 3` | (Đang chờ) | **Kích hoạt Fast Retransmit!** |
| **9** | Client gửi lại Chunk 1 | `base=1, next=5, edge=5, dup=0` | Nhận 1 $\rightarrow$ slot[1], `expected` dồn toa lên 5 | Server nhận đủ, `wnd = 0 + 4 - 4 = 0`. |
| **10**| Client nhận ACK(5, 0) | `base=5, next=5, edge=5, dup=0` | `expected=5, next_write=0, wnd=0` | Cửa sổ đóng hoàn toàn, Client dừng gửi. |

---

### 5.2. Kịch bản 2: Tắc nghẽn bộ đệm Server (Zero-Window) & Thoát Deadlock qua Persist Timer

- **Giả định thông số:** Server ghi đĩa chậm (`DrainMs = 50ms`), tỷ lệ mất xác nhận `AckLoss% = 20%`. Bộ đệm Server bị lấp đầy, khung ACK mở cửa sổ bị rơi trên mạng.

```mermaid
sequenceDiagram
    autonumber
    actor C as "Client (base, edge)"
    actor S as "Server (expected, next_write, wnd)"

    Note over C,S: Server bị đầy bộ đệm, gửi ACK wnd=0
    S-->>C: T_ACK [seq=4, wnd=0]
    Note over C: Nhận wnd=0: edge = base = 4.<br/>Khóa cửa sổ, bật Persist Timer 200ms.

    Note over S: Server ghi xong Chunk 0 xuống đĩa.<br/>next_write=1, giải phóng 1 slot: wnd=1.<br/>Server gửi ACK mở cửa sổ.
    S--xC: T_ACK [seq=4, wnd=1] (BỊ MẤT DO ACKLOSS%)
    Note over C,S: TÌNH TRẠNG DEADLOCK XUẤT HIỆN!<br/>Client tưởng wnd=0 nên ngồi chờ.<br/>Server tưởng Client đã nhận ACK nên ngồi chờ dữ liệu.

    Note over C: Persist Timer hết hạn 200ms!<br/>Client gửi khung thăm dò T_PROBE.
    C->>S: T_PROBE (Thăm dò cửa sổ)
    Note over S: Nhận T_PROBE: Trả lời ngay wnd hiện tại
    S-->>C: T_ACK [seq=4, wnd=1] (Phản hồi probe)
    Note over C: Client nhận ACK: edge = 4 + 1 = 5.<br/>CỬA SỔ ĐÃ MỞ LẠI! Thoát khỏi Deadlock.<br/>Hủy Persist Timer.
    C->>S: DATA 4 [len=4096]
```

---

### 5.3. Kịch bản 3: Gói đến lệch thứ tự (Out-of-Order) & Quấn vòng Circular Buffer

- **Giả định thông số:** $B = 4$. Client phát liên tiếp các chunk. Chunk 1 đến muộn, chunk 2 và 3 đến trước. Sau đó chu kỳ quay vòng đến chunk 5.

```mermaid
sequenceDiagram
    autonumber
    actor C as Client
    actor S as "Server Slots (B=4)"

    Note over C,S: Giai đoạn 1: Lệch thứ tự
    C->>S: Chunk 0 (Lưu slot 0, expected = 1)
    C->>S: Chunk 2 (Lưu slot 2, expected vẫn = 1)
    C->>S: Chunk 3 (Lưu slot 3, expected vẫn = 1)
    Note over S: Trạng thái: slot 0 (seq 0), slot 2 (seq 2), slot 3 (seq 3). Ô 1 TRỐNG.

    Note over C,S: Giai đoạn 2: Lấp khoảng trống và Dồn toa
    C->>S: Chunk 1 Đến muộn (Lưu slot 1)
    Note over S: Vòng lặp dồn toa quét qua: expected nhảy vọt từ 1 lên 4!

    Note over C,S: Giai đoạn 3: Quấn vòng bộ đệm (Wrap-Around)
    Note over S: Ghi xong Chunk 0 xuống đĩa: next_write = 1. Slot 0 trống.
    C->>S: Chunk 4 seq 4 (Lưu slot 0, slot.seq = 4)
    Note over S: Slot 0 giờ chứa chunk 4 (seq=4) thay vì chunk 0 cũ.<br/>Trường slot.seq bảo vệ không bị xung đột.
```

---

### 5.4. Kịch bản 4: Hỏng dữ liệu Payload (CRC32 Error) & Kỹ thuật Xả cạn (Draining Payload)

- **Giả định thông số:** Client phát một khung dữ liệu có payload bị làm sai lệch bit do `Corrupt%`.

```mermaid
sequenceDiagram
    autonumber
    actor C as "Client TCP Stream"
    actor S as "Server recv_frame()"

    C->>S: Header 16B (len=4096, crc=0xAAAA) kèm Payload hỏng
    Note over S: 1. Đọc đúng 16B Header bằng recv_all()
    Note over S: 2. Nhận thấy len = 4096 lớn hơn 0
    Note over S: 3. BẮT BUỘC ĐỌC TIẾP 4096B PAYLOAD bằng recv_all()
    Note over S: 4. Tính lại CRC32: 0xBBBB khác 0xAAAA trong Header
    Note over S: 5. Phát hiện lỗi CRC: Trả về mã RF_CRC
    Note over S: Vì 4096B payload đã được rút sạch khỏi socket,<br/>con trỏ đọc TCP đứng chính xác ở Byte đầu của Khung tiếp theo!
    Note over S: Server âm thầm loại bỏ khung hỏng, KHÔNG gửi ACK.
    Note over C: Client không nhận được ACK: Hết hạn RTO và Truyền lại.
```

> [!IMPORTANT]
> **Tại sao bắt buộc phải đọc cạn Payload khi CRC bị lỗi?**
> Do TCP là dòng byte liên tục không có ranh giới, nếu khi phát hiện CRC sai (hoặc nghi ngờ gói lỗi) mà Server dừng lại không đọc `len` byte payload ra khỏi socket, thì ở lần gọi `recv_frame()` tiếp theo, Server sẽ đọc nhầm dữ liệu nhị phân của payload cũ làm 16 byte header của khung mới $\rightarrow$ Toàn bộ luồng byte bị trượt ranh giới (*Desynchronization*) và giao thức sụp đổ hoàn toàn!

---

### 5.5. Kịch bản 5: Client đứt kết nối đột ngột & Quy trình Rollback Unlink / SIGCHLD

- **Giả định thông số:** Client đang tải lên dở một file 100MB, đến chunk 50/25600 thì người dùng đột ngột bấm `Ctrl+C` hoặc mất mạng.

```mermaid
sequenceDiagram
    autonumber
    actor C as "Client OS"
    actor SC as "Server Child Process"
    actor SP as "Server Parent Process"

    Note over C: Người dùng bấm Ctrl+C (Tiến trình Client bị tắt)
    C->>SC: Kernel gửi gói tin cờ TCP FIN / RST
    Note over SC: Hàm recv() trả về 0 (EOF) hoặc -1 (ECONNRESET)<br/>recv_frame() trả về RF_EOF / RF_ERR
    Note over SC: KÍCH HOẠT QUY TRÌNH ROLLBACK:<br/>1. close(fd) đóng file ghi dở.<br/>2. unlink(target_path) XÓA SẠCH FILE RÁC KHỎI ĐĨA.<br/>3. free(slots) giải phóng RAM bộ đệm.<br/>4. exit(0) kết thúc tiến trình con.
    SC-->>SP: Tiến trình con chết, Kernel gửi tín hiệu SIGCHLD
    Note over SP: Hàm sigchld_handler() được kích hoạt bất đồng bộ:<br/>while(waitpid(-1, NULL, WNOHANG) &gt; 0);<br/>Dọn dẹp sạch tiến trình con, KHÔNG ĐỂ LẠI ZOMBIE PROCESS!
```

---

## 6. SO SÁNH CHUYÊN SÂU VỚI DOUG LEA CLASSIC REACTOR PATTERN

### 6.1. Giới thiệu Bài báo Kinh điển của Doug Lea ("Scalable IO in Java")
Năm 2001-2002, Giáo sư Doug Lea (Đại học Bang New York tại Oswego, tác giả gói `java.util.concurrent`) đã xuất bản bài báo và tài liệu thuyết trình kinh điển mang tựa đề: **"Scalable IO in Java"**.

Trong tài liệu này, Doug Lea chỉ ra hạn chế chí mạng của mô hình máy chủ truyền thống: **Mô hình Một Luồng/Tiến trình cho Mỗi Kết nối (Thread/Process-Per-Connection)**:
- Mỗi khi có client mới kết nối, server phải cấp phát một tiến trình (`fork()`) hoặc một luồng (`pthread_create()`).
- Khi số lượng kết nối đồng thời tăng cao (vấn đề $C10K$ - 10,000 kết nối đồng thời), hệ thống sụp đổ vì:
  1. Cạn kiệt bộ nhớ RAM do mỗi luồng/tiến trình chiếm dụng stack và bảng trang riêng.
  2. Chi phí chuyển ngữ cảnh (Context Switching Overhead) của CPU vượt quá thời gian xử lý công việc hữu ích.
  3. Hầu hết các luồng đều ở trạng thái phong bế (Blocked I/O) ngồi chờ dữ liệu mạng đến.

Để giải quyết triệt để vấn đề này, Doug Lea chuẩn hóa việc áp dụng **Mẫu hình Lò phản ứng (Reactor Pattern)** (vốn được đề xuất bởi GS. Douglas Schmidt trong mẫu hình kiến trúc POSA2) cho các hệ thống I/O mạng quy mô lớn.

---

### 6.2. Phân tích Ba Biến Thể Reactor của Doug Lea

Doug Lea chia kiến trúc xử lý I/O mạng theo hướng sự kiện (Event-Driven) thành 3 cấp độ tiến hóa:

#### Cấp độ 1: Classic Single-Threaded Reactor (Reactor Đơn luồng)
- **Cấu trúc:** Sử dụng **duy nhất 1 luồng** chạy vòng lặp sự kiện (Event Loop).
- **Bộ phân phối sự kiện (Demultiplexer / Selector):** Sử dụng các system call như `select()`, `poll()`, hoặc `epoll()` để theo dõi trạng thái I/O của toàn bộ các socket.
- **Phân tách hai vai trò độc lập:**
  1. `Acceptor`: Đăng ký lắng nghe sự kiện `OP_ACCEPT` trên `listen_sock`. Khi có kết nối mới, `Acceptor` chấp nhận kết nối và tạo ra một đối tượng `Handler` tương ứng.
  2. `Handler`: Đăng ký lắng nghe sự kiện `OP_READ` và `OP_WRITE` trên socket kết nối của client. `Handler` chịu trách nhiệm đọc dữ liệu, giải mã (decode), xử lý nghiệp vụ (compute), đóng gói (encode) và gửi phản hồi.
- **Nhược điểm chí mạng:** Vì chỉ có 1 luồng duy nhất, nếu một `Handler` thực hiện tác vụ tính toán nặng (như tính toán MD5) hoặc gọi một thao tác I/O phong bế (như ghi file xuống đĩa với độ trễ `DrainMs`), **toàn bộ Event Loop sẽ bị đóng băng**, khiến tất cả các client khác bị treo theo.

#### Cấp độ 2: Multithreaded Reactor (Worker Thread Pool)
- Nhằm khắc phục nhược điểm của Cấp độ 1, Doug Lea đề xuất phân tách rạch ròi giữa **Xử lý I/O mạng** và **Xử lý Nghiệp vụ / Tính toán**:
- **Reactor Thread:** Vẫn là một luồng đơn, nhưng chỉ chuyên tâm làm một việc duy nhất: giám sát các sự kiện mạng non-blocking (`read` byte từ socket vào buffer, hoặc `write` byte từ buffer ra socket).
- **Worker Thread Pool:** Khi Reactor đã đọc đủ dữ liệu của một thông điệp, nó đóng gói thành một Task và đẩy vào hàng đợi công việc của một Thread Pool. Các luồng Worker sẽ thực hiện tính toán CPU (tính CRC32, băm MD5) hoặc thực hiện ghi đĩa (`write`, `fsync`). Khi xử lý xong, Worker chuyển kết quả về cho Reactor để gửi ra mạng.

#### Cấp độ 3: Multiple Reactors (Mô hình Main-Sub Reactor / Reactor Pool)
- Đây là đỉnh cao kiến trúc I/O mạng hiện đại, được áp dụng trong hầu hết các hệ thống hiệu năng cao ngày nay (như **Netty, Nginx, Memcached, Envoy**):
- **MainReactor (1 hoặc vài luồng):** Chỉ chuyên tâm lắng nghe cổng máy chủ (`listen_sock`), chấp nhận kết nối mới (`accept()`), và ngay lập tức bàn giao socket kết nối đó cho một trong các `SubReactor` theo thuật toán Round-Robin.
- **SubReactor Pool (N luồng, thường bằng số nhân CPU):** Mỗi `SubReactor` sở hữu một Selector/epoll riêng biệt. Nó tiếp nhận các socket từ `MainReactor` và chạy vòng lặp Event Loop độc lập để xử lý toàn bộ vòng đời I/O của nhóm socket đó.

---

### 6.3. Sơ đồ Kiến trúc So sánh Trực quan (Mermaid Architecture)

#### Sơ đồ 1: Mô hình Đa tiến trình `fork()` hiện tại của HW7
```mermaid
flowchart TD
    subgraph Parent_Process ["Parent Process (Tiến trình Cha)"]
        L["listen_sock"] --> AC["accept() loop"]
        AC -->|"fork() khi có Client mới"| FK{"fork()"}
    end

    subgraph Child_Process_1 ["Child Process 1 (RAM riêng biệt)"]
        FK -->|"pid=0"| C1["serve_client()"]
        C1 --> P1["poll() I/O và DrainMs"]
        P1 --> D1["Ghi đĩa file 1"]
    end

    subgraph Child_Process_2 ["Child Process 2 (RAM riêng biệt)"]
        FK -->|"pid=0"| C2["serve_client()"]
        C2 --> P2["poll() I/O và DrainMs"]
        P2 --> D2["Ghi đĩa file 2"]
    end

    subgraph Child_Process_N ["Child Process N (RAM riêng biệt)"]
        FK -->|"pid=0"| CN["serve_client()"]
        CN --> PN["poll() I/O và DrainMs"]
        PN --> DN["Ghi đĩa file N"]
    end
```

#### Sơ đồ 2: Mô hình Doug Lea Classic Single-Threaded Reactor
```mermaid
flowchart TD
    subgraph Single_Thread ["Single Thread Event Loop"]
        SEL["Demultiplexer (epoll / poll / select)"] -->|"dispatch()"| DP{"Event Type"}
        DP -->|"OP_ACCEPT"| ACC["Acceptor (accept connection)"]
        ACC -->|"tạo mới"| HND["Handler per Socket"]
        DP -->|"OP_READ"| RD["Handler.read() (non-blocking)"]
        RD --> DC["Handler.decode() (Framing)"]
        DC --> COMP["Handler.compute() (Xử lý nghiệp vụ)"]
        COMP --> ENC["Handler.encode()"]
        ENC --> WR["Handler.send()"]
    end
    COMP -.->|"NGUY CƠ: Ghi đĩa chậm DrainMs<br/>sẽ làm đóng băng toàn bộ Event Loop!"| SEL
```

#### Sơ đồ 3: Mô hình Doug Lea Multiple Reactors (Main-Sub Reactor + Worker Pool)
```mermaid
flowchart TD
    subgraph Main_Reactor ["Main Reactor Thread"]
        MR["Main Reactor (epoll)"] -->|"OP_ACCEPT"| ACC["Acceptor"]
        ACC -->|"Phân phối Round-Robin"| DISP{"Dispatch to SubReactors"}
    end

    subgraph SubReactor_1 ["SubReactor 1 (CPU Core 1)"]
        DISP --> SR1["SubReactor 1 (epoll)"]
        SR1 -->|"I/O non-blocking"| H1["Handlers Group 1"]
    end

    subgraph SubReactor_2 ["SubReactor 2 (CPU Core 2)"]
        DISP --> SR2["SubReactor 2 (epoll)"]
        SR2 -->|"I/O non-blocking"| H2["Handlers Group 2"]
    end

    subgraph Worker_Pool ["Worker Thread Pool (Disk và CPU Tasks)"]
        H1 -->|"Đẩy tác vụ ghi đĩa DrainMs và MD5"| Q["Task Queue"]
        H2 -->|"Đẩy tác vụ ghi đĩa DrainMs và MD5"| Q
        Q --> W1["Worker Thread 1"]
        Q --> W2["Worker Thread 2"]
        Q --> W3["Worker Thread 3"]
    end
```

---

### 6.4. Ma trận Đánh giá Kỹ thuật (Trade-off Matrix)

| Tiêu chí So sánh Kỹ thuật | Kiến trúc HW7 hiện tại (`fork()` Multi-Process) | Doug Lea Single-Threaded Reactor | Doug Lea Multiple Reactors + Worker Pool |
| :--- | :--- | :--- | :--- |
| **Khả năng chịu tải đồng thời (Concurrency / C10K)** | **Rất thấp:** Giới hạn ở vài chục đến vài trăm client. Khi số kết nối lớn, hệ thống cạn kiệt PID và bảng tiến trình hệ điều hành. | **Trung bình:** Phục vụ được hàng nghìn client trên 1 luồng nếu tác vụ xử lý nhanh và không bị nghẽn đĩa. | **Cực cao ($C10K \rightarrow C10M$):** Hàng chục nghìn đến hàng triệu kết nối đồng thời với hiệu năng tuyến tính theo số lõi CPU. |
| **Mức tiêu hao bộ nhớ (Memory / RAM Footprint)** | **Rất cao ($O(N)$ lớn):** Mỗi client chiếm 1 tiến trình riêng (~ vài MB RAM cho Page Table, Task Struct, User/Kernel Stack riêng). | **Cực thấp ($O(N)$ nhỏ):** Chỉ tốn bộ nhớ lưu trạng thái kết nối (`connection_context_t` vài KB) trong không gian người dùng. | **Tối ưu:** Cấp phát bộ đệm tập trung qua bộ đệm vòng dùng chung hoặc ByteBuf pool. |
| **Chi phí chuyển ngữ cảnh (Context Switching)** | **Rất đắt đỏ:** Heavy OS Process Context Switch. CPU phải đổi con trỏ thanh ghi CR3 (đổi bảng trang MMU), làm xóa sạch bộ nhớ đệm TLB và L1/L2 Cache. | **Bằng 0:** Toàn bộ việc điều phối diễn ra trong không gian người dùng (User-space Event Loop) của 1 luồng duy nhất. | **Rất thấp:** Chỉ có chuyển ngữ cảnh giữa các luồng worker khi có tác vụ trong hàng đợi. |
| **Khả năng cô lập lỗi (Fault Isolation / Blast Radius)** | **Tuyệt đối:** Mỗi client chạy trong một không gian địa chỉ ảo độc lập. Nếu 1 tiến trình con bị Segfault hoặc tràn bộ nhớ, tiến trình cha và các client khác vẫn hoạt động bình thường. | **Kém:** 1 lỗi bộ nhớ (Segmentation Fault) hoặc vòng lặp vô hạn ở 1 Handler sẽ làm **sập toàn bộ máy chủ**, tất cả client đều bị ngắt kết nối. | **Khá:** Lỗi ở Worker thread có thể bắt và cô lập được; lỗi ở SubReactor chỉ ảnh hưởng đến phân vùng socket mà luồng đó quản lý. |
| **Độ phức tạp mã nguồn (Code Complexity & Framing)** | **Rất đơn giản & Trực quan:** Code tuần tự, thẳng hàng. Tầng ứng dụng thoải mái gọi `recv_all()` blocking để nhận đủ 16 byte header. | **Phức tạp:** Phải viết **State Machine** để lưu trạng thái đọc dở từng byte (Partial Framing Accumulation). Không thể dùng `recv_all()` blocking. | **Rất phức tạp:** Đòi hỏi kỹ thuật đồng bộ đa luồng (Locks, Condition Variables, Lock-free Queues, State Machine). |
| **Tác động của I/O đĩa chậm (`DrainMs`)** | **Hoàn hảo:** Mỗi tiến trình con tự chờ bằng `poll()` mà không ảnh hưởng tới tiến trình con khác nhờ cơ chế đa nhiệm của HĐH. | **Thảm họa:** Thao tác chờ đĩa sẽ khóa chặt Event Loop duy nhất, khiến toàn bộ các client khác bị dừng nhận/trả ACK. | **Hoàn hảo:** Tác vụ ghi đĩa được đẩy ra hàng đợi Worker Pool, Reactor thread hoàn toàn rảnh tay để tiếp tục nhận/gửi gói mạng. |

---

### 6.5. Đoạn mã Khung C (Skeleton C Code) minh họa Refactor sang Reactor

Để minh họa cụ thể cách chuyển đổi từ kiến trúc `fork()` sang kiến trúc Reactor phi phong bế (Non-blocking Event-Driven Reactor) trong ngôn ngữ C, dưới đây là bản thiết kế khung sử dụng `poll()`:

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define MAX_CLIENTS 1024
#define HDR_LEN 16

/* Cac trang thai cua State Machine doc khung tin non-blocking */
typedef enum {
    STATE_READ_HDR,     /* Dang doc 16 byte Header */
    STATE_READ_PAYLOAD, /* Dang doc Payload theo len */
    STATE_PROCESS_FRAME /* Da du khung tin, san sang xu ly */
} read_state_t;

/* Ngu canh ket noi dai dien cho moi Handler */
typedef struct {
    int          fd;
    read_state_t state;
    uint8_t      hdr_buf[HDR_LEN];
    size_t       hdr_bytes;
    uint8_t      payload_buf[4608];
    size_t       payload_bytes;
    uint32_t     expected_len;
    /* Circular buffer va trang thai cua so truot cua Client nay */
    uint32_t     expected_seq;
    uint32_t     next_write;
} client_context_t;

/* Thiet lap socket sang che do Non-blocking */
static int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/* Reactor Dispatcher Loop */
int main(int argc, char *argv[]) {
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    set_nonblocking(listen_fd);
    
    struct sockaddr_in srv_addr = { .sin_family = AF_INET, .sin_port = htons(5500), .sin_addr.s_addr = INADDR_ANY };
    bind(listen_fd, (struct sockaddr *)&srv_addr, sizeof(srv_addr));
    listen(listen_fd, 128);

    struct pollfd fds[MAX_CLIENTS];
    client_context_t *contexts[MAX_CLIENTS] = {0};
    int nfds = 1;

    fds[0].fd = listen_fd;
    fds[0].events = POLLIN;

    printf("[Reactor] Event loop started on port 5500...\n");

    while (1) {
        int poll_res = poll(fds, nfds, -1);
        if (poll_res < 0) { if (errno == EINTR) continue; break; }

        /* 1. Xu ly Acceptor tren listen_fd */
        if (fds[0].revents & POLLIN) {
            struct sockaddr_in cli_addr;
            socklen_t len = sizeof(cli_addr);
            int client_fd = accept(listen_fd, (struct sockaddr *)&cli_addr, &len);
            if (client_fd >= 0) {
                set_nonblocking(client_fd);
                fds[nfds].fd = client_fd;
                fds[nfds].events = POLLIN;
                
                client_context_t *ctx = calloc(1, sizeof(client_context_t));
                ctx->fd = client_fd;
                ctx->state = STATE_READ_HDR;
                contexts[nfds] = ctx;
                nfds++;
                printf("[Acceptor] New client accepted, fd=%d\n", client_fd);
            }
        }

        /* 2. Dispatch cac su kien tren cac Client Handlers */
        for (int i = 1; i < nfds; i++) {
            if (fds[i].revents & POLLIN) {
                client_context_t *ctx = contexts[i];
                
                /* Non-blocking State Machine thay the hoan toan cho recv_all() */
                if (ctx->state == STATE_READ_HDR) {
                    ssize_t r = recv(ctx->fd, ctx->hdr_buf + ctx->hdr_bytes, 
                                     HDR_LEN - ctx->hdr_bytes, 0);
                    if (r > 0) {
                        ctx->hdr_bytes += r;
                        if (ctx->hdr_bytes == HDR_LEN) {
                            /* Trich xuat do dai payload tu Header */
                            ctx->expected_len = ((uint32_t)ctx->hdr_buf[8] << 24) |
                                                ((uint32_t)ctx->hdr_buf[9] << 16) |
                                                ((uint32_t)ctx->hdr_buf[10] << 8) |
                                                ctx->hdr_buf[11];
                            ctx->payload_bytes = 0;
                            ctx->state = (ctx->expected_len > 0) ? STATE_READ_PAYLOAD : STATE_PROCESS_FRAME;
                        }
                    } else if (r == 0 || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
                        /* Client dong ket noi hoac loi */
                        close(ctx->fd);
                        free(ctx);
                        fds[i] = fds[nfds - 1];
                        contexts[i] = contexts[nfds - 1];
                        nfds--;
                        i--;
                        continue;
                    }
                }

                if (ctx->state == STATE_READ_PAYLOAD) {
                    ssize_t r = recv(ctx->fd, ctx->payload_buf + ctx->payload_bytes,
                                     ctx->expected_len - ctx->payload_bytes, 0);
                    if (r > 0) {
                        ctx->payload_bytes += r;
                        if (ctx->payload_bytes == ctx->expected_len) {
                            ctx->state = STATE_PROCESS_FRAME;
                        }
                    }
                }

                if (ctx->state == STATE_PROCESS_FRAME) {
                    /* Xu ly nghiep vu (Kiem tra CRC32, cap nhat bo dem vong, gui ACK) */
                    printf("[Handler] Complete frame received from fd=%d, payload_len=%u\n", 
                           ctx->fd, ctx->expected_len);
                    
                    /* Reset lai state de don nhan khung tin tiep theo */
                    ctx->state = STATE_READ_HDR;
                    ctx->hdr_bytes = 0;
                    ctx->payload_bytes = 0;
                }
            }
        }
    }
    return 0;
}
```

#### Bài học Cốt lõi khi Refactor sang Reactor Pattern:
1. **Loại bỏ hoàn toàn các hàm blocking như `recv_all()` và `send_all()`:** Trong kiến trúc Reactor, nếu một hàm gọi `recv()` và bị treo lại chờ dữ liệu, toàn bộ các client khác trên Event Loop sẽ bị đóng băng.
2. **Bắt buộc phải áp dụng State Machine kết hợp Bộ đệm tích lũy (Buffer Accumulation):** Mỗi kết nối client phải lưu trữ một ngữ cảnh riêng (`client_context_t`) ghi nhớ mình đã đọc được bao nhiêu byte của Header, bao nhiêu byte của Payload để khi có sự kiện `POLLIN` tiếp theo, hệ thống có thể đọc nối tiếp chính xác mà không làm rách ranh giới thông điệp.

---

## 7. HỆ THỐNG GIẢ LẬP LỖI MẠNG (FAULT INJECTION PIPELINE)

### 7.1. Nguyên lý can thiệp hạt giống ngẫu nhiên

Đường ống giả lập lỗi được xây dựng dựa trên hàm đánh giá xác suất `chance(double percent)` ([util.c:L59-L64](./util.c#L59-L64)):
```c
int chance(double percent)
{
    if (percent <= 0.0) return 0;
    if (percent >= 100.0) return 1;
    double r = (double)rand() / ((double)RAND_MAX + 1.0);
    return (r * 100.0) < percent;
}
```

Để ngăn chặn hiện tượng các tiến trình con sinh ra dãy số ngẫu nhiên giống hệt nhau (do thừa kế trạng thái `rand()` từ tiến trình cha sau `fork()`), mỗi tiến trình con và client đều phải tái khởi tạo hạt giống độc lập:
```c
srand((unsigned int)(time(NULL) ^ getpid()));
```

#### Bốn Điểm Can thiệp Giả lập Lỗi:
1. **Giả lập Mất gói dữ liệu (`Loss%` tại Client):** Trước khi truyền một khung `T_DATA`, nếu `chance(loss_pct)` trả về `1`, Client tăng biến đếm `faults_dropped++` và **hoàn toàn không gọi lệnh `send_frame()`** ([client.c:L83-L86](./client.c#L83-L86)).
2. **Giả lập Hỏng dữ liệu Payload (`Corrupt%` tại Client):** Nếu `chance(corrupt_pct)` trả về `1`, Client tăng biến `faults_corrupted++`, thực hiện đảo bit byte đầu tiên của payload (`corrupted_data[0] ^= 0xFF`), sau đó mới đóng khung và tính CRC32 trên dữ liệu hỏng ([client.c:L94-L97](./client.c#L94-L97)). Khi Server nhận, mã CRC32 sẽ không khớp với header, làm kích hoạt lỗi `RF_CRC`.
3. **Giả lập Mất xác nhận (`AckLoss%` tại Server):** Khi Server nhận một chunk hợp lệ, nếu `chance(ack_loss)` trả về `1`, Server tăng biến `acks_dropped++` và cố tình không gọi lệnh gửi khung `T_ACK` ([server.c:L244-L246](./server.c#L244-L246)).
4. **Giả lập Đĩa ghi chậm (`DrainMs` tại Server):** Cấu hình độ trễ tối thiểu giữa hai lần ghi đĩa liên tiếp bằng tham số timeout của hàm `poll()`.

---

### 7.2. Bốn quan hệ bất biến (Invariants) bảo chứng hệ thống

Hệ thống được chứng minh là vận hành chính xác và tin cậy tuyệt đối khi và chỉ khi thỏa mãn đồng thời **4 Quan hệ Bất biến (Mathematical Invariants)** sau mỗi phiên truyền tải:

1. **Bất biến Phục hồi Mất mát (Loss Recovery Invariant):**
   $$\text{Transmissions} - \text{TotalChunks} = \text{Retx}_{\text{Fast}} + \text{Retx}_{\text{Timeout}} \ge \text{Faults}_{\text{Dropped}} + \text{Faults}_{\text{Corrupted}}$$
   *Ý nghĩa:* Mọi chunk bị bỏ rơi hoặc bị làm hỏng dữ liệu trong quá trình truyền đều được cơ chế Fast Retransmit hoặc RTO Timeout phát hiện và truyền lại thành công.
2. **Bất biến Toàn vẹn Dữ liệu Khung (Integrity Invariant):**
   $$\text{BadCRC}_{\text{Server}} \equiv \text{Faults}_{\text{Corrupted (Client)}}$$
   *Ý nghĩa:* 100% các byte dữ liệu bị đảo bit ở Client đều được hàm `recv_frame()` trên Server phát hiện chính xác thông qua kiểm tra mã đa thức CRC-32, không có bất kỳ khung tin hỏng nào lọt qua bộ lọc.
3. **Bất biến Tuân thủ Cửa sổ Nhận (Window Conformance Invariant):**
   $$\text{OutsideWindow}_{\text{Server}} \equiv 0$$
   *Ý nghĩa:* Client kiểm soát chặt chẽ điều kiện `next < edge`, tuyệt đối không bao giờ phát dữ liệu vượt quá kích thước bộ đệm mà Server đã công bố, ngăn ngừa 100% nguy cơ tràn bộ đệm nhận.
4. **Bất biến Giới hạn Dung lượng Bộ đệm (Buffer Boundedness Invariant):**
   $$\text{PeakBuffer}_{\text{Server}} \le B \quad (\text{BufferChunks})$$
   *Ý nghĩa:* Số lượng ô nhớ bị chiếm dụng đồng thời trong mảng vòng của Server không bao giờ vượt quá ngưỡng $B$ ô đã cấp phát ban đầu.

---

## 8. TỔNG KẾT VÀ TÀI LIỆU THAM KHẢO CHUẨN MỰC

### 8.1. Bảng tóm tắt các hằng số giao thức then chốt (`proto.h`)

| Tên hằng số | Giá trị | Ý nghĩa kỹ thuật |
| :--- | :---: | :--- |
| `CHUNK_SIZE` | `4096` bytes | Kích thước dữ liệu chuẩn của một chunk (vừa vặn 1 Memory Page của Linux). |
| `HDR_LEN` | `16` bytes | Độ dài tiêu đề cố định của khung tin giao thức. |
| `MAX_PAYLOAD` | `4608` bytes | Kích thước tối đa của phần payload một khung tin (`CHUNK_SIZE + 512`). |
| `DEFAULT_BUF` | `16` slots | Số ô nhớ đệm nhận mặc định của Server ($16 \times 4096 = 64$ KB). |
| `MAX_INFLIGHT` | `256` chunks | Giới hạn tối đa số chunk được phép đang bay chưa nhận được ACK ($256 \times 4096 = 1$ MB). |
| `RTO_INIT_MS` | `200` ms | Thời gian timeout truyền lại ban đầu của Client. |
| `RTO_MAX_MS` | `3000` ms | Thời gian timeout truyền lại tối đa sau các bước nhân đôi Exponential Backoff. |
| `PERSIST_MS` | `200` ms | Chu kỳ phát khung thăm dò `T_PROBE` khi cửa sổ nhận của Server bằng 0. |
| `IDLE_MS` | `30000` ms | Thời gian tối đa Server chờ Client gửi dữ liệu trước khi hủy phiên do bất hoạt. |

---

### 8.2. Danh mục Tiêu chuẩn RFC & Tài liệu Kinh điển

1. **RFC 793 (STD 7):** *Transmission Control Protocol (TCP)* - Jon Postel, DARPA (1981).
   - Đặc tả nền tảng về kết nối hướng dòng byte, cơ chế bắt tay 3 bước, số thứ tự tuần tự và xác nhận biên nhận.
2. **RFC 896:** *Congestion Control in IP/TCP Internetworks (Nagle's Algorithm)* - John Nagle (1984).
   - Mô tả thuật toán Nagle gom gói nhỏ và cơ sở lý luận của tùy chọn vô hiệu hóa `TCP_NODELAY`.
3. **RFC 1122 (STD 3):** *Requirements for Internet Hosts -- Communication Layers* - R. Braden (1989).
   - Đặc tả chuẩn mực về cơ chế Zero-Window Probing và bộ hẹn giờ Persist Timer chống deadlock.
4. **RFC 5681:** *TCP Congestion Control (Fast Retransmit & Fast Recovery)* - M. Allman, V. Paxson, E. Blanton (2009).
   - Chuẩn hóa thuật toán Fast Retransmit kích hoạt khi nhận đủ 3 Duplicate ACKs.
5. **RFC 6298:** *Computing TCP's Retransmission Timer* - V. Paxson, M. Allman, J. Chu, M. Sargent (2011).
   - Thuật toán tính toán RTO và cơ chế nhân đôi thời gian chờ Exponential Backoff khi xảy ra mất gói.
6. **Doug Lea:** *"Scalable IO in Java"* - State University of New York at Oswego (2001/2002).
   - Bài giảng và tài liệu thiết kế kiến trúc kinh điển định hình mẫu hình Reactor Pattern (Single-Threaded, Worker Pool, Main-Sub Reactor) cho các hệ thống I/O mạng hiện đại.
