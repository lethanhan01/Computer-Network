# BÀI TẬP TUẦN 7 – IT4062: TRUYỀN TỆP LỚN TIN CẬY QUA TCP SOCKET

**Hạn nộp:** Cuối buổi học hiện tại (thời lượng làm bài 135 phút), điểm cộng cho các sinh viên nộp bài đúng và sớm nhất.  
**Yêu cầu nộp bài:**

- Tạo `Makefile` để biên dịch (có mục tiêu `all`, `clean`, biên dịch với `-Wall -Wextra -Werror`). Tên file thực thi sau khi biên dịch là `server` và `client`.
- Đóng gói tất cả file mã nguồn và `Makefile` vào một file nén có tên theo định dạng `HotenSV_MSSV_HW7.zip`. Ví dụ: `NguyenVanA_20161234_HW7.zip` _(không kèm file thực thi, file `.o` và thư mục `received_files`)_.
- Nộp bài theo quy định.

**Gói khởi đầu `HW7_starter.zip` do giảng viên cung cấp gồm:**

- `proto.h`: Hằng số giao thức, mã định danh loại khung tin (`enum frame_type`), cấu trúc header (`frame_hdr_t`) và khai báo hàm.
- `util.c`: Hàm tính CRC32, đồng hồ đơn điệu `now_ms()`, bộ giả lập lỗi `chance()`, hàm băm MD5 theo khối.
- `net.c`: Khung các hàm mạng cần cài đặt (`send_all`, `recv_all`, `build_frame`, `send_frame`, `recv_frame`).
- `gen_files.sh`: Script sinh dữ liệu thử nghiệm có nội dung cố định (`sample_text.txt`, `empty.bin`, `one_chunk.bin`, `chunk_plus1.bin`, `medium.bin`, large_data.bin`large_data.bin`).
- _Mã nguồn HW6 (menu, kiểm tra xâu alphanumeric, fork tiến trình con, MD5, kiểm tra tệp tin) được phép tái sử dụng._

**Bối cảnh & Mục tiêu bài tập:**

> Trong HW6, chương trình chỉ nhận file dưới 10MB và gửi một mạch toàn bộ dữ liệu qua `send()`. HW7 loại bỏ hoàn toàn giới hạn dung lượng: client có thể gửi file có kích thước tuỳ ý (từ 0 byte tới hàng GB) thông qua một **giao thức tầng ứng dụng tự quản lý độ tin cậy**.  
> File được chia thành các chunk 4096 byte, mỗi chunk có số thứ tự (`seq`) và mã kiểm tra toàn vẹn `CRC32`. Server xác nhận bằng `ACK`, client truyền lại chunk bị mất hoặc hỏng. Server công bố số ô còn trống trong bộ đệm nhận (`wnd`), client điều chỉnh lượng chunk đang gửi theo con số đó và tạm dừng khi bộ đệm đầy.  
> Do trên loopback mạng gần như hoàn hảo không có dữ liệu nào bị mất, chương trình được trang bị các tham số giả lập lỗi (bỏ gửi chunk, làm hỏng byte payload của chunk, bỏ gửi ACK, ghi đĩa chậm) để kiểm chứng khả năng vận hành tin cậy của các cơ chế trên.

---

## 📑 Mục lục (Table of Contents)

- [1. Phía Server](#1-phía-server)
  - [1.1. Khởi động & Tham số dòng lệnh](#11-khởi-động--tham-số-dòng-lệnh)
  - [1.2. Xử lý dữ liệu từ Client gửi lên](#12-xử-lý-dữ-liệu-từ-client-gửi-lên)
- [2. Phía Client](#2-phía-client)
  - [2.1. Kết nối & Tham số dòng lệnh](#21-kết-nối--tham-số-dòng-lệnh)
  - [2.2. Giao diện Menu tương tác](#22-giao-diện-menu-tương-tác)
  - [2.3. Các chức năng chi tiết](#23-các-chức-năng-chi-tiết)
- [3. Giao thức khung tin trên TCP (Application-Level Framing)](#3-giao-thức-khung-tin-trên-tcp)
  - [3.1. Cấu trúc khung (Frame Format)](#31-cấu-trúc-khung-frame-format)
  - [3.2. Danh mục các loại khung tin (Frame Types)](#32-danh-mục-các-loại-khung-tin-frame-types)
  - [3.3. Quy tắc phía gửi (Client Sliding Window)](#33-quy-tắc-phía-gửi-client-sliding-window)
  - [3.4. Diễn biến mẫu: Cửa sổ B = 4, mất DATA 1, đĩa ghi chậm](#34-diễn-biến-mẫu-cửa-sổ-b--4-mất-data-1-đĩa-ghi-chậm)
- [4. Log mẫu thực tế (Sample Output)](#4-log-mẫu-thực-tế-sample-output)
  - [4.1. Phiên A: Giả lập lỗi và ghi chậm](#41-phiên-a-giả-lập-lỗi-và-ghi-chậm)
  - [4.2. Phiên B: File lớn 100 MiB không lỗi](#42-phiên-b-file-lớn-100-mib-không-lỗi)
  - [4.3. Các quan hệ bất biến cần đảm bảo](#43-các-quan-hệ-bất-biến-cần-đảm-bảo)
- [5. Bảng mô tả chi tiết hành vi chương trình (43 Test Cases)](#5-bảng-mô-tả-chi-tiết-hành-vi-chương-trình)
  - [5.1. Khởi động & xử lý tham số dòng lệnh (STT 1.1 - 1.7)](#51-khởi-động--xử-lý-tham-số-dòng-lệnh)
  - [5.2. Chế độ 1: Gửi xâu ký tự bất kỳ (STT 2.1 - 2.8)](#52-chế-độ-1-gửi-xâu-ký-tự-bất-kỳ)
  - [5.3. Chế độ 2: Truyền tệp không lỗi (STT 3.1 - 3.9)](#53-chế-độ-2-truyền-tệp-không-lỗi)
  - [5.4. Mất gói, hỏng gói và truyền lại (STT 4.1 - 4.4)](#54-mất-gói-hỏng-gói-và-truyền-lại)
  - [5.5. Kiểm soát luồng theo bộ đệm server (STT 5.1 - 5.3)](#55-kiểm-soát-luồng-theo-bộ-đệm-server)
  - [5.6. Độ bền & Quản lý vòng đời tiến trình (STT 6.1 - 6.6)](#56-độ-bền--quản-lý-vòng-đời-tiến-trình)
- [6. Yêu cầu chất lượng mã nguồn](#6-yêu-cầu-chất-lượng-mã-nguồn)
- [7. Thang điểm](#7-thang-điểm)

---

## 1. Phía Server

### 1.1. Khởi động & Tham số dòng lệnh

Server được chạy ở số hiệu cổng bất kỳ theo cú pháp:

```bash
./server <PortNumber> [BufferChunks] [DrainMs] [AckLoss%]
```

Ví dụ:

```bash
./server 5500
./server 5500 8 2 10
```

| Tham số        | Giá trị               | Ý nghĩa                                                                                                                                                                                                                          |
| :------------- | :-------------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `BufferChunks` | 1 - 4096, mặc định 16 | Số ô của bộ đệm nhận, mỗi ô chứa một chunk (4096 byte). Quyết định cửa sổ nhận tối đa mà server công bố.                                                                                                                         |
| DrainMs        | 0 - 10000, mặc định 0 | Giả lập ghi đĩa chậm: sau khi ghi một chunk xuống file, server chờ ít nhất DrainMs mili giây mới ghi chunk kế tiếp. Việc chờ phải thực hiện bằng timeout của poll(), vì server vẫn phải nhận và xác nhận khung đến trong lúc đó. |
| AckLoss%       | 0 - 90, mặc định 0    | Xác suất mỗi khung ACK bị server bỏ (không gọi send).                                                                                                                                                                            |

- **Kiểm tra tính hợp lệ của tham số:** Nếu thiếu tham số, cổng không hợp lệ (không phải số nguyên hoặc ngoài dải `1 - 65535`) hoặc tham số tuỳ chọn ngoài dải quy định, in hướng dẫn cú pháp và thoát chương trình với mã lỗi khác 0 (`exit code != 0`).
- **Mô hình phục vụ:** Server sử dụng `fork()` để tạo một tiến trình con phục vụ riêng cho mỗi client kết nối. Socket ở cả hai đầu đều phải kích hoạt tùy chọn `TCP_NODELAY` (vô hiệu hóa thuật toán Nagle) do các khung ACK có kích thước nhỏ (16 byte) cần được chuyển đi ngay lập tức.

### 1.2. Xử lý dữ liệu từ Client gửi lên

_(Mọi dữ liệu trao đổi giữa client và server đều được đóng gói trong các khung tin chuẩn, xem chi tiết ở [Mục 3](#3-giao-thức-khung-tin-trên-tcp))._

- **Trường hợp 1 (Client gửi xâu ký tự):** Giữ nguyên quy tắc như HW6. Server nhận xâu qua khung `STR`, kiểm tra tính hợp lệ (chỉ chứa chữ cái và chữ số), tính MD5 in hoa, tách thành xâu chữ cái và xâu chữ số, rồi gửi về client bằng hai khung `LETTERS` và `DIGITS`. Nếu xâu chứa ký tự không hợp lệ, server gửi khung `ERR` với thông báo lỗi.
- **Trường hợp 2 (Client gửi tệp):**
  1. **Nhận khung `FBEGIN`** (chứa 8 byte kích thước file và tên file):
     - Tên file hợp lệ phải có độ dài từ 1 đến 255 byte, không chứa ký tự `/`, `\` hay byte `0` và phải khác `.`, `..`.
     - Nếu tên không hợp lệ: Gửi khung `ERR` với nội dung `Error: Invalid file name` và quay lại trạng thái chờ lệnh.
     - Nếu tên hợp lệ: Tạo file trong thư mục `received_files/` theo định dạng:
       ```text
       received_files/<IP>_<port>_<original_filename>
       ```
       _(Ví dụ: `received_files/127.0.0.1_34550_medium.bin`, tự động tạo thư mục `received_files/` nếu chưa tồn tại)._
  2. **Trả khung `ACK` ban đầu:** Gửi `ACK` với `seq = 0` và `wnd = BufferChunks` để đồng ý nhận file và công bố kích thước cửa sổ nhận ban đầu cho client.
  3. **Bộ đệm nhận mảng vòng (Circular Buffer):**
     - Bộ đệm gồm $B = \text{BufferChunks}$ ô nhớ, mỗi ô chứa đúng một chunk (4096 byte).
     - Server duy trì 2 chỉ số quản lý:
       - `expected`: Chỉ số của chunk đầu tiên chưa nhận được (tất cả các chunk có số thứ tự $< \text{expected}$ đều đã nhận trọn vẹn).
       - `next_write`: Chỉ số của chunk đầu tiên chưa được ghi xuống đĩa.
     - Một chunk có chỉ số $s$ chỉ được chấp nhận khi nằm trong cửa sổ:
       $$\text{expected} \le s < \text{next\_write} + B$$
       và được lưu trữ vào ô nhớ $s \pmod B$, kể cả khi chunk tới sai thứ tự (out-of-order).
     - Chunk có $s < \text{expected}$ (chunk cũ/trùng lặp) hoặc $s \ge \text{next\_write} + B$ (nằm ngoài cửa sổ nhận) sẽ bị loại bỏ.
  4. **Gửi ACK tích lũy (Cumulative ACK):**
     - Sau mỗi khung `DATA` có mã CRC32 chính xác (kể cả khi là khung trùng, khung đến sai thứ tự hoặc khung ngoài cửa sổ), server gửi khung `ACK` phản hồi:
       $$\text{seq} = \text{expected}, \quad \text{wnd} = \text{next\_write} + B - \text{expected}$$
     - Các khung `DATA` có CRC sai sẽ bị **loại bỏ trong im lặng**, server tuyệt đối không gửi `ACK`.
  5. **Ghi đĩa & Băm MD5 dòng (Streaming MD5):**
     - Ghi các chunk xuống file theo đúng thứ tự tuần tự: Chunk `next_write` chỉ được phép ghi xuống đĩa khi `next_write < expected`.
     - Mã MD5 của file được cập nhật liên tục trong quá trình ghi từng chunk (`md5_update()`). Tuyệt đối **không** nạp toàn bộ file vào bộ nhớ RAM.
  6. **Mở lại cửa sổ & Phản hồi PROBE:**
     - Khi cửa sổ nhận đang bằng 0 (`wnd = 0`) rồi được mở lại do vừa ghi xong một chunk xuống đĩa (`next_write` tăng), server gửi ngay một khung `ACK` cập nhật cửa sổ tới client.
     - Khi nhận được khung `PROBE` từ client, server lập tức gửi lại khung `ACK` với trạng thái hiện tại (`seq = expected`, `wnd`).
  7. **Nhận khung `FEND`** (`seq = tổng số chunk`):
     - Kiểm tra đã nhận đủ toàn bộ chunk của file, ghi nốt toàn bộ các chunk còn tồn trong bộ đệm xuống đĩa (bỏ qua độ trễ `DrainMs`).
     - Gửi khung `FMD5` chứa mã MD5 của file (32 ký tự hex IN HOA, không tách xâu) để client đối chiếu tính toàn vẹn.
  8. **Hiển thị thông tin & Thống kê trên màn hình Server:**
     - In đường dẫn lưu file, kích thước thực tế, mã băm MD5 và bảng thống kê nhận:
       - Số chunk: tổng số chunk, số chunk trùng (duplicate), số chunk sai thứ tự (out-of-order), số chunk sai CRC (bad CRC), số chunk ngoài cửa sổ (outside window).
       - Số lượng ACK: số ACK đã gửi, số ACK bị bỏ giả lập.
       - Bộ đệm: kích thước bộ đệm, mức chiếm dụng đỉnh (peak) và số lần công bố cửa sổ bằng 0.
     - Nếu là file văn bản (không chứa byte 0) có kích thước $\le$ 64KB: in thêm toàn bộ nội dung file ra terminal.
  9. **Xử lý ngắt kết nối đột ngột & Lỗi truyền:**
     - Khi client ngắt kết nối giữa chừng, không gửi dữ liệu quá 30 giây (`IDLE_MS = 30000`) hoặc khi ghi đĩa thất bại: Xoá ngay file đang ghi dở, in thông báo `Transfer aborted ...` và `Partial file removed.`. Tiến trình con kết thúc nếu kết nối đã mất.

> [!IMPORTANT]
>
> - Bộ nhớ của server phải độc lập với kích thước file tải lên: RAM chỉ tỷ lệ thuận với $B = \text{BufferChunks}$ ($B \times 4096\text{ byte}$).
> - Độ trễ `DrainMs` phải được thực hiện bằng tham số timeout của lời gọi hàm `poll()`, tuyệt đối không dùng `sleep()` vì trong lúc chờ ghi đĩa server vẫn phải tiếp tục nhận khung tin đến và gửi ACK xác nhận.

---

## 2. Phía Client

### 2.1. Kết nối & Tham số dòng lệnh

Client khởi động với tham số dòng lệnh là địa chỉ IP và số hiệu cổng của server, kèm theo 2 tham số giả lập lỗi tuỳ chọn:

```bash
./client <IPAddress> <PortNumber> [Loss%] [Corrupt%]
```

Ví dụ:

```bash
./client 127.0.0.1 5500
./client 127.0.0.1 5500 5 1
```

| Tham số  | Giá trị            | Ý nghĩa                                                                                            |
| :------- | :----------------- | :------------------------------------------------------------------------------------------------- |
| Loss%    | 0 - 90, mặc định 0 | Xác suất mỗi lần gửi một khung DATA bị bỏ: client không gọi send nhưng vẫn tính là một lần truyền. |
| Corrupt% | 0 - 90, mặc định 0 | Xác suất một khung DATA bị đổi một byte trong payload sau khi đã tính CRC.                         |

_(Cả hai tham số giả lập lỗi `Loss%` và `Corrupt%` đều được áp dụng cho cả lần gửi đầu tiên và các lần truyền lại sau đó)._

- **Kiểm tra tham số:** Kiểm tra tính hợp lệ của địa chỉ IP và số hiệu cổng. Báo lỗi và thoát nếu không thể kết nối tới server.

### 2.2. Giao diện Menu tương tác

```text
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice:
```

### 2.3. Các chức năng chi tiết

- **Chức năng Chế độ 1 (`Send any string`):** Giữ nguyên quy tắc từ HW6.
- **Chức năng Chế độ 2 (`Send file content`):**
  1. Người dùng nhập đường dẫn tệp từ bàn phím. Nếu nhấn Enter rỗng (chuỗi rỗng), in thông báo `Empty path, returning to menu.` và quay lại MENU chính.
  2. **Kiểm tra tệp tại client:** Tệp có tồn tại không (`stat`), có đúng là tệp thông thường không (`S_ISREG`), có mở được không. Không còn giới hạn 10MB, tệp 0 byte được coi là hợp lệ.
  3. **Tính MD5 cục bộ:** Tính toán mã MD5 của file bằng một lượt đọc theo khối (`pread`/`fread`), không nạp toàn bộ file vào bộ nhớ RAM. Bộ nhớ của client tuyệt đối không tăng theo kích thước file.
  4. **Bắt đầu truyền file:** Gửi khung `FBEGIN`, chờ phản hồi `ACK` hoặc `ERR` từ server trong thời gian tối đa 5 giây. Sau đó thực hiện truyền các chunk theo cơ chế **cửa sổ trượt** (xem quy tắc chi tiết ở [Mục 3.3](#33-quy-tắc-phía-gửi-client-sliding-window)).
  5. **Hoàn tất và đối chiếu:** Khi toàn bộ các chunk đã được ACK, client gửi khung `FEND`, sau đó chờ nhận khung `FMD5` từ server:
     - Nếu mã MD5 server trả về khớp với mã MD5 client tự tính: In `Check: Match`.
     - Nếu sai lệch: In `Check: Mismatch`.
  6. **In khối thống kê truyền tin:** In chi tiết số lần truyền, số lần truyền lại (chia rõ: timeout, fast retransmit), số lỗi giả lập (dropped, corrupted), số khung PROBE gửi đi, thời gian thực hiện (`Elapsed`), và thông lượng trung bình (`Throughput`), sau đó quay lại MENU chính.
- **Chức năng Thoát (Chọn `3` hoặc `EOF` / `Ctrl+D`):**
  - Đóng kết nối TCP và thoát chương trình với mã trạng thái thành công (`exit code 0`).

---

## 3. Giao thức khung tin trên TCP (Application-Level Framing)

### 3.1. Cấu trúc khung (Frame Format)

Mọi thông điệp trao đổi giữa client và server trong cả hai chiều đều được đóng gói thành một khung tin chuẩn gồm **Header 16 byte cố định** và phần **Payload** tùy biến theo từng loại thông điệp.

Tất cả các số nguyên nhiều byte (16-bit, 32-bit, 64-bit) trong Header và Payload đều phải được chuyển đổi sang định dạng **Big-Endian** (Network Byte Order). Không được ghi trực tiếp cấu trúc struct ra socket nhằm tránh sai lệch do padding của trình biên dịch.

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

| Offset | Kích thước | Trường | Ý nghĩa                                                                                                                                                 |
| :----: | :--------: | :----- | :------------------------------------------------------------------------------------------------------------------------------------------------------ |
|   0    |     1      | type   | Loại khung (bảng 3.2)                                                                                                                                   |
|   1    |     1      | flags  | Dự trữ, luôn gửi 0                                                                                                                                      |
|   2    |     2      | wnd    | Chỉ dùng trong ACK: số ô còn trống của bộ đệm nhận. Các khung khác gửi 0.                                                                               |
|   4    |     4      | seq    | DATA: chỉ số chunk (từ 0). ACK: chỉ số chunk đầu tiên chưa nhận, nghĩa là mọi chunk có chỉ số nhỏ hơn đã nhận đủ (ACK tích lũy). FEND: tổng số chunk.   |
|   8    |     4      | len    | Số byte payload, tối đa 4608. Vượt quá thì coi là lỗi giao thức và đóng kết nối.                                                                        |
|   12   |     4      | crc32  | CRC32 (đa thức IEEE 802.3, kết quả giống crc32() của zlib) tính trên 12 byte đầu của header nối với payload. Kiểm thử: CRC32("123456789") = 0xCBF43926. |

> [!IMPORTANT]
> **Quy định về Chunk & Xử lý sai lệch CRC32:**
>
> - Kích thước chuẩn của một chunk là **4096 byte** (`CHUNK_SIZE`). Chunk cuối cùng của file có thể có kích thước ngắn hơn.
> - Chunk thứ $i$ chứa các byte từ vị trí $4096 \times i$ của file. File có độ dài $n$ byte sẽ gồm $\lceil n / 4096 \rceil$ chunk (tệp 0 byte sẽ có 0 chunk).
> - Đối với khung tin có độ dài `len` hợp lệ nhưng sai mã kiểm tra `crc32`, tiến trình nhận **bắt buộc phải đọc hết toàn bộ `len` byte payload** từ socket rồi mới hủy khung. Điều này đảm bảo luồng byte TCP không bị mất đồng bộ ranh giới của các khung tin kế tiếp.

### 3.2. Danh mục các loại khung tin (Frame Types)

|  Mã  | Tên     | Hướng | Payload / ghi chú                                                              |
| :--: | :------ | :---: | :----------------------------------------------------------------------------- |
| 0x01 | STR     | C → S | Xâu ký tự của Chế độ 1.                                                        |
| 0x02 | LETTERS | S → C | Xâu chữ cái của MD5.                                                           |
| 0x03 | DIGITS  | S → C | Xâu chữ số của MD5.                                                            |
| 0x04 | ERR     | S → C | Thông báo lỗi dạng văn bản (không kèm ký tự kết thúc).                         |
| 0x10 | FBEGIN  | C → S | 8 byte kích thước file (big-endian) rồi tên file (không có đường dẫn thư mục). |
| 0x11 | DATA    | C → S | seq = chỉ số chunk, payload là nội dung chunk.                                 |
| 0x12 | ACK     | S → C | seq = chunk đầu tiên chưa nhận, wnd = số ô trống. Không có payload.            |
| 0x13 | PROBE   | C → S | Thăm dò khi cửa sổ bằng 0. Server đáp bằng ACK hiện tại.                       |
| 0x14 | FEND    | C → S | Báo đã gửi và được ACK đủ, seq = tổng số chunk.                                |
| 0x15 | FMD5    | S → C | 32 ký tự hex IN HOA của MD5 toàn file.                                         |

### 3.3. Quy tắc phía gửi (Client Sliding Window)

Client duy trì 3 biến trạng thái để điều khiển cửa sổ trượt:

- `base`: Chỉ số của chunk đầu tiên chưa được xác nhận (chưa nhận được ACK).
- `next`: Chỉ số của chunk kế tiếp sẽ được gửi lần đầu tiên.
- `edge = seq + wnd` (lấy từ khung `ACK` mới nhất): Ranh giới trên của cửa sổ nhận mà server cho phép gửi (client chỉ được phép gửi các chunk có chỉ số $< \text{edge}$).

**Các quy tắc vận hành:**

1. **Điều kiện gửi chunk mới:** Client được phép gửi chunk `next` khi đồng thời thỏa mãn cả 3 điều kiện:
   $$\text{next} < \text{total} \quad \text{và} \quad \text{next} < \text{edge} \quad \text{và} \quad \text{next} < \text{base} + 256$$
   _(Tối đa 256 chunk đang bay - in-flight chưa được xác nhận)._
2. **Đọc tệp trực tiếp:** Mỗi lần gửi mới hoặc truyền lại, client đọc chunk từ file trên đĩa bằng hàm `pread(fd, buf, len, i * 4096)`. Tuyệt đối không lưu đệm các chunk đã gửi trong bộ nhớ RAM.
3. **Thăm dò cửa sổ 0 (Zero-Window Probing):** Khi cửa sổ nhận bằng 0 (không còn chunk nào đang chờ ACK và $\text{next} \ge \text{edge}$), định kỳ mỗi 200 ms (`PERSIST_MS = 200`), client gửi một khung `PROBE` cho đến khi nhận được `ACK` có $\text{wnd} > 0$.
4. **Không dùng vòng lặp bận (Busy-waiting):** Mọi thao tác chờ đợi (chờ dữ liệu hoặc chờ timeout) phải được thực hiện thông qua **một lời gọi hàm `poll()` duy nhất** trên socket với thời gian timeout được tính chính xác bằng thời điểm hẹn giờ gần nhất trừ thời điểm hiện tại (sử dụng đồng hồ `CLOCK_MONOTONIC`). Tuyệt đối không dùng `sleep()` cố định.
5. **Lọc ACK cũ & Thống kê lỗi giả lập:**
   - Bỏ qua các khung `ACK` có $\text{seq} < \text{base}$ (ACK đến trễ/cũ).
   - Khung `DATA` bị giả lập bỏ gửi (`Loss%`) hoặc bị làm hỏng byte payload (`Corrupt%`) vẫn được tính là một lần truyền đầy đủ trong bảng thống kê cuối cùng.

### 3.4. Diễn biến mẫu: Cửa sổ B = 4, mất DATA 1, đĩa ghi chậm

Kịch bản giả định trong các bước 2 – 4 server chưa kịp ghi chunk nào xuống đĩa (`next_write = 0`).

```mermaid
sequenceDiagram
    autonumber
    actor Client
    actor Server

    Note over Client,Server: Bước 1: Khởi tạo kết nối & Thỏa thuận cửa sổ ban đầu
    Client->>Server: FBEGIN (size, filename)
    Server-->>Client: ACK (seq=0, wnd=4)

    Note over Client,Server: Bước 2: Client gửi DATA 0, 1, 2, 3 (DATA 1 bị drop)
    Client->>Server: DATA 0
    Server-->>Client: ACK (seq=1, wnd=3)
    Note over Client: DATA 1 bị bỏ giả lập (không gọi send)
    Client->>Server: DATA 2
    Server-->>Client: ACK (seq=1, wnd=3) [ACK trùng lần 1]
    Client->>Server: DATA 3
    Server-->>Client: ACK (seq=1, wnd=3) [ACK trùng lần 2]

    Note over Client,Server: Bước 3: Client nhận ACK(1, 3) -> base = 1
    Note over Client,Server: Bước 4: Hết RTO 200 ms -> Truyền lại DATA 1
    Client->>Server: DATA 1 (Truyền lại)
    Note over Server: Nhận DATA 1: expected nhảy từ 1 lên 4<br>(vì 2, 3 đã nằm sẵn trong bộ đệm)<br>wnd = 0 + 4 - 4 = 0
    Server-->>Client: ACK (seq=4, wnd=0) [Cửa sổ nhận đóng lại]

    Note over Client,Server: Bước 5: Nhận ACK(4, 0) -> edge = 4 = next -> Cửa sổ đóng, client dừng gửi
    Note over Server: Ghi xong chunk 0 xuống đĩa: next_write = 1<br>wnd = 1 + 4 - 4 = 1
    Server-->>Client: ACK (seq=4, wnd=1) [Gửi ngay để cập nhật mở cửa sổ]

    Note over Client,Server: Bước 6: Nhận ACK(4, 1) -> edge = 5 -> Tiếp tục gửi DATA 4
    Client->>Server: DATA 4
    Note over Client,Server: (Nếu ACK mở cửa sổ ở bước 5 bị mất, sau 200 ms client gửi PROBE và server đáp lại bằng ACK(4, wnd=1))
```

|  #  | Client                                                      | Server                                                                                                        |
| :-: | :---------------------------------------------------------- | :------------------------------------------------------------------------------------------------------------ |
|  1  | Gửi FBEGIN                                                  | Tạo file, gửi ACK(seq=0, wnd=4)                                                                               |
|  2  | Gửi DATA 0, 1, 2, 3 (DATA 1 bị giả lập mất, không gọi send) | Nhận DATA 0: expected = 1, gửi ACK(seq=1, wnd=3)                                                              |
|  3  | Nhận ACK(1, 3): base = 1                                    | Nhận DATA 2 và 3, lưu ở ô 2 và ô 3, expected vẫn là 1, gửi ACK(1, 3) hai lần (ACK trùng)                      |
|  4  | Hết RTO 200 ms: gửi lại DATA 1                              | Nhận DATA 1: expected nhảy từ 1 lên 4 vì 2, 3 đã nằm sẵn trong bộ đệm, wnd = 0 + 4 - 4 = 0, gửi ACK(4, wnd=0) |
|  5  | Nhận ACK(4, 0): edge = 4 = next, cửa sổ đóng, ngừng gửi     | Ghi xong chunk 0: next_write = 1, wnd = 1 + 4 - 4 = 1, gửi ngay ACK(4, wnd=1) để cập nhật cửa sổ              |
|  6  | Nhận ACK(4, 1): edge = 5, gửi DATA 4                        | Nếu ACK ở bước 5 bị mất, sau 200 ms client gửi PROBE và server đáp bằng ACK(4, wnd=1)                         |

---

## 4. Log mẫu thực tế (Sample Output)

### 4.1. Phiên A: Giả lập lỗi và ghi chậm

Kịch bản thử nghiệm: Server giới hạn bộ đệm nhận $B = 8$ ô, giả lập ghi đĩa chậm 2 ms mỗi chunk (`DrainMs = 2`). Phía Client cấu hình mất 5% chunk (`Loss% = 5`) và làm hỏng 1% chunk (`Corrupt% = 1`). Dữ liệu kiểm thử được sinh bằng script `gen_files.sh`.

```bash
# Lệnh khởi chạy:
# Server:
./server 5500 8 2

# Client:
./client 127.0.0.1 5500 5 1
```

#### Server Log (Phiên A):

```text
TCP server started at port 5500. Waiting for clients...
[127.0.0.1:34550] Client connected.
[127.0.0.1:34550] Received string: "hust"
    MD5          : E5F981B4FA005CB38EA23777166BC34B
    Letters      : EFBFACBEABCB
    Digits       : 59814005382377716634
[127.0.0.1:34550] Received string: "Ab15CD$"
[127.0.0.1:34550] -> Error: String contains non-alphanumeric characters. Error message sent.
[127.0.0.1:34550] Receiving file: "sample_text.txt" (127 bytes, 1 chunks, buffer 8 chunks)
[127.0.0.1:34550] Received file: "sample_text.txt"
    Saved at     : received_files/127.0.0.1_34550_sample_text.txt
    File size    : 127 bytes
----------------------- FILE CONTENT -----------------------
Hello! This is a sample text file for HW7 - IT4062.
TCP Reliable File Transfer - Sliding Window.
Line 3: 0123456789 ABCDEFGHIJ
------------------------ END CONTENT -----------------------
    MD5          : D9A93C2CE5237527CA66B13D33608700
    Chunks       : 1 total, 0 duplicate, 0 out-of-order, 0 bad CRC, 0 outside window
    ACKs         : 2 sent, 0 dropped (simulated)
    Buffer       : 8 chunks, peak 1, zero window advertised 0 times
[127.0.0.1:34550] Receiving file: "medium.bin" (1048576 bytes, 256 chunks, buffer 8 chunks)
[127.0.0.1:34550] Received file: "medium.bin"
    Saved at     : received_files/127.0.0.1_34550_medium.bin
    File size    : 1048576 bytes
    MD5          : C8B6665F8379688D3470CF72D5D49584
    Chunks       : 256 total, 0 duplicate, 20 out-of-order, 4 bad CRC, 0 outside window
    ACKs         : 407 sent, 0 dropped (simulated)
    Buffer       : 8 chunks, peak 8, zero window advertised 150 times
[127.0.0.1:34550] Client disconnected.
```

#### Client Log (Phiên A):

```text
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 1
Enter string: hust
Letters: EFBFACBEABCB
Digits : 59814005382377716634
Check  : Match
Enter string: Ab15CD$
Error: String contains non-alphanumeric characters
Enter string:
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 2
Enter file path: sample_text.txt
Sending 'sample_text.txt' (127 bytes, 1 chunks of 4096 bytes)...
Sent 127 bytes of file 'sample_text.txt' to server.
MD5: D9A93C2CE5237527CA66B13D33608700
Check: Match
--- Transfer statistics ---
Chunks            : 1
Transmissions     : 1 (retransmitted 0: 0 timeout, 0 fast retransmit)
Simulated faults  : 0 dropped, 0 corrupted
Zero-window probes: 0
Elapsed           : 0.00 s
Throughput        : 0.00 MB/s
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 2
Enter file path: medium.bin
Sending 'medium.bin' (1048576 bytes, 256 chunks of 4096 bytes)...
Sent 1048576 bytes of file 'medium.bin' to server.
MD5: C8B6665F8379688D3470CF72D5D49584
Check: Match
--- Transfer statistics ---
Chunks            : 256
Transmissions     : 275 (retransmitted 19: 15 timeout, 4 fast retransmit)
Simulated faults  : 15 dropped, 4 corrupted
Zero-window probes: 0
Elapsed           : 3.73 s
Throughput        : 0.27 MB/s
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 3
Connection closed. Goodbye!
```

---

### 4.2. Phiên B: File lớn 100 MiB không lỗi

Kịch bản thử nghiệm: Truyền file có kích thước 100 MiB (lớn gấp hơn 10 lần giới hạn của HW6), không giả lập lỗi, server cấu hình bộ đệm mặc định 64 ô.

```bash
# Server:
./server 5501 64 0

# Client:
./client 127.0.0.1 5501
```

#### Server Log (Phiên B):

```text
TCP server started at port 5501. Waiting for clients...
[127.0.0.1:56140] Client connected.
[127.0.0.1:56140] Receiving file: "large_data.bin" (104857600 bytes, 25600 chunks, buffer 64 chunks)
[127.0.0.1:56140] Received file: "large_data.bin"
    Saved at     : received_files/127.0.0.1_56140_large_data.bin
    File size    : 104857600 bytes
    MD5          : BA08B6DD4BF5637FF79F591439826A01
    Chunks       : 25600 total, 0 duplicate, 0 out-of-order, 0 bad CRC, 0 outside window
    ACKs         : 25601 sent, 0 dropped (simulated)
    Buffer       : 64 chunks, peak 1, zero window advertised 0 times
[127.0.0.1:56140] Client disconnected.
```

#### Client Log (Phiên B):

```text
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 2
Enter file path: large_data.bin
Sending 'large_data.bin' (104857600 bytes, 25600 chunks of 4096 bytes)...
Sent 104857600 bytes of file 'large_data.bin' to server.
MD5: BA08B6DD4BF5637FF79F591439826A01
Check: Match
--- Transfer statistics ---
Chunks            : 25600
Transmissions     : 25600 (retransmitted 0: 0 timeout, 0 fast retransmit)
Simulated faults  : 0 dropped, 0 corrupted
Zero-window probes: 0
Elapsed           : 1.06 s
Throughput        : 94.34 MB/s
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 3
Connection closed. Goodbye!
```

### 4.3. Các quan hệ bất biến cần đảm bảo

Các thông số như cổng ngẫu nhiên, số lần timeout hay thời gian truyền có thể dao động giữa các lần chạy do yếu tố ngẫu nhiên của giả lập lỗi. Tuy nhiên, các quan hệ sau **bắt buộc phải luôn đúng** khi không có sự cố mạng vật lý:

1. Số lần truyền lại của client **không nhỏ hơn** tổng số khung bị bỏ (`dropped`) và bị làm hỏng (`corrupted`).
2. Số khung `bad CRC` ghi nhận trên server **luôn bằng** số khung bị làm hỏng (`corrupted`) phía client.
3. Chỉ số `outside window` trên server **luôn bằng 0**: Client tuyệt đối không bao giờ gửi vượt quá cửa sổ đã được công bố.
4. Mức chiếm dụng đỉnh `peak` của bộ đệm **không bao giờ vượt quá** `BufferChunks`.

---

## 5. Bảng mô tả chi tiết hành vi chương trình

### 5.1. Khởi động & xử lý tham số dòng lệnh

| STT | Tình huống / Đầu vào                                         | Hiển thị tại Client                                                       | Hiển thị tại Server                                                                                          | Ý nghĩa / Quy tắc kỹ thuật                                                                                      |
| :-: | :----------------------------------------------------------- | :------------------------------------------------------------------------ | :----------------------------------------------------------------------------------------------------------- | :-------------------------------------------------------------------------------------------------------------- |
| 1.1 | Khởi động server thành công<br>`./server 5500`               | (Chưa kết nối)                                                            | `TCP server started at port 5500. Waiting for clients...`                                                    | Mở socket TCP, SO_REUSEADDR, bind, listen.                                                                      |
| 1.2 | Server thiếu tham số<br>`./server`                           | (Không áp dụng)                                                           | `Usage: ./server PortNumber [BufferChunks] [DrainMs] [AckLoss%]`<br>`Example: ./server 5500`<br>(mã lỗi ≠ 0) | Bắt lỗi thiếu cổng.                                                                                             |
| 1.3 | Cổng không hợp lệ<br>`./server abc`<br>`./server 99999`      | (Không áp dụng)                                                           | `Error: Invalid port number 'abc' (must be 1 - 65535)`<br>(mã lỗi ≠ 0)                                       | Cổng là số nguyên trong dải 1 - 65535.                                                                          |
| 1.4 | Tham số tuỳ chọn sai<br>`./server 5500 0`                    | (Không áp dụng)                                                           | `Error: BufferChunks must be 1 - 4096`<br>(mã lỗi ≠ 0)                                                       | Kiểm tra cả ba tham số tuỳ chọn, dải giá trị như mục 1.                                                         |
| 1.5 | Client kết nối thành công<br>`./client 127.0.0.1 5500`       | In MENU (1. Send any string, 2. Send file content, 3. Exit)               | `[127.0.0.1:34550] Client connected.`                                                                        | Bắt tay 3 bước TCP, server fork() tiến trình con phục vụ riêng. Hai đầu bật TCP_NODELAY vì ACK chỉ dài 16 byte. |
| 1.6 | Client sai tham số<br>`./client`<br>`./client 127.0.0.1 abc` | `Usage: ./client IPAddress PortNumber [Loss%] [Corrupt%]`<br>(mã lỗi ≠ 0) | (Không có kết nối)                                                                                           | Bắt lỗi tham số trước khi tạo socket.                                                                           |
| 1.7 | Client không kết nối được<br>`./client 127.0.0.1 59999`      | `connect: Connection refused`<br>(mã lỗi ≠ 0)                             | (Không có)                                                                                                   | Server chưa bật hoặc sai cổng.                                                                                  |

### 5.2. Chế độ 1: Gửi xâu ký tự bất kỳ (Send any string)

| STT | Tình huống / Đầu vào                       | Hiển thị tại Client                                                         | Hiển thị tại Server                                                                                                                                    | Ý nghĩa / Quy tắc kỹ thuật                                                                                 |
| :-: | :----------------------------------------- | :-------------------------------------------------------------------------- | :----------------------------------------------------------------------------------------------------------------------------------------------------- | :--------------------------------------------------------------------------------------------------------- |
| 2.1 | Xâu chữ thường<br>hust                     | `Letters: EFBFACBEABCB`<br>`Digits : 59814005382377716634`<br>Check : Match | `[127.0.0.1:34550] Received string: "hust"`<br>`MD5 : E5F981B4FA005CB38EA23777166BC34B`<br>`Letters : EFBFACBEABCB`<br>`Digits : 59814005382377716634` | Server băm MD5 in hoa, tách 2 xâu và gửi về bằng hai khung LETTERS, DIGITS. Client tự băm đối chiếu Match. |
| 2.2 | Xâu hỗn hợp chữ hoa / thường<br>Hi         | `Letters: CAFEEFAEDFC`<br>`Digits : 152989398789625206918`<br>Check : Match | ... Received string: "Hi"<br>`MD5 : C1A5298F939E87E8F962A5EDFC206918`<br>`Letters : CAFEEFAEDFC`<br>`Digits : 152989398789625206918`                   | Phân biệt chữ hoa / thường, băm chuẩn MD5.                                                                 |
| 2.3 | Xâu cả chữ và số<br>1a2b3cd                | `Letters: BEBFBCCFCBBDF`<br>`Digits : 2731308865246901993`<br>Check : Match | ... Received string: "1a2b3cd"<br>`MD5 : 2B7E3B1FB3C0C8F86C5246B901B99DF3`<br>`Letters : BEBFBCCFCBBDF`<br>`Digits : 2731308865246901993`              | Xâu alphanumeric chuẩn.                                                                                    |
| 2.4 | Xâu chỉ chứa chữ số<br>123456              | `Letters: EADCBAABBEEFFE`<br>`Digits : 103949595605720883`<br>Check : Match | ... Received string: "123456"<br>`MD5 : E10ADC3949BA59ABBE56E057F20F883E`<br>`Letters : EADCBAABBEEFFE`<br>`Digits : 103949595605720883`               | Tách đúng chữ cái và chữ số trong chuỗi băm (MD5 của xâu số vẫn có chữ cái A-F).                           |
| 2.5 | Xâu có ký tự đặc biệt<br>Ab15CD$           | `Error: String contains non-alphanumeric characters`                        | ... Received string: "Ab15CD$"<br>`-> Error: String contains non-alphanumeric characters. Error message sent.`                                         | Server từ chối tính MD5, gửi khung ERR, phiên làm việc không bị ngắt.                                      |
| 2.6 | Xâu có dấu cách<br>hello world             | `Error: String contains non-alphanumeric characters`                        | ... Received string: "hello world"<br>`-> Error: String contains non-alphanumeric characters. Error message sent.`                                     | Dấu cách không phải chữ hay số.                                                                            |
| 2.7 | Xâu dài hơn 1024 ký tự                     | `Error: String too long (max 1024 characters)`                              | (Không nhận yêu cầu gửi)                                                                                                                               | Client chặn ngay, không gửi khung STR.                                                                     |
| 2.8 | Kết thúc Chế độ 1<br>(nhấn Enter xâu rỗng) | Quay lại MENU chính                                                         | (Duy trì kết nối TCP)                                                                                                                                  | Dòng rỗng là tín hiệu kết thúc Chế độ 1.                                                                   |

### 5.3. Chế độ 2: Truyền tệp không lỗi (Send file content)

_Các tệp thử nghiệm được sinh ra bằng lệnh `bash gen_files.sh`. Mã băm MD5 hiển thị theo dạng in hoa của chương trình._

| STT | Tình huống / Đầu vào                          | Hiển thị tại Client                                                                                                                                                                      | Hiển thị tại Server                                                                                                                                                                                    | Ý nghĩa / Quy tắc kỹ thuật                                                                                                                |
| :-: | :-------------------------------------------- | :--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------- |
| 3.1 | Tệp text nhỏ<br>sample_text.txt (127 B)       | `Sending 'sample_text.txt' (127 bytes, 1 chunks of 4096 bytes)...`<br>`Sent 127 bytes of file 'sample_text.txt' to server.`<br>`MD5: D9A93C2CE5237527CA66B13D33608700`<br>`Check: Match` | ... Receiving file: "sample*text.txt" (127 bytes, 1 chunks, ...)<br>`Saved at : received_files/127.0.0.1*<port>\_sample_text.txt`<br>`File size : 127 bytes`<br>(nội dung file)<br>`MD5 : D9A93C2C...` | Tệp text ≤ 64KB: in nội dung trên server, lưu file, trả MD5 đối chiếu Match.                                                              |
| 3.2 | Tệp rỗng<br>empty.bin (0 B)                   | `Sending 'empty.bin' (0 bytes, 0 chunks ...)`<br>`MD5: D41D8CD98F00B204E9800998ECF8427E`<br>`Check: Match`                                                                               | `File size  : 0 bytes`<br>`MD5        : D41D8CD98F00B204E9800998ECF8427E`                                                                                                                              | Không có DATA nào, FBEGIN rồi FEND ngay. Server vẫn tạo file rỗng.                                                                        |
| 3.3 | Đúng 1 chunk<br>one_chunk.bin (4096 B)        | ... 4096 bytes, 1 chunks ...<br>`MD5: D7A69EF02A9C6AAC4A2AC5E4C78C192D`<br>`Check: Match`                                                                                                | `File size  : 4096 bytes`<br>`MD5        : D7A69EF02A9C6AAC4A2AC5E4C78C192D`                                                                                                                           | Biên chunk: không sinh chunk thứ hai rỗng.                                                                                                |
| 3.4 | Dư 1 byte<br>chunk_plus1.bin (4097 B)         | ... 4097 bytes, 2 chunks ...<br>`MD5: 552569900E01D6A2A49B4A3347D18272`<br>`Check: Match`                                                                                                | `File size  : 4097 bytes`<br>`MD5        : 552569900E01D6A2A49B4A3347D18272`                                                                                                                           | Chunk cuối chỉ có 1 byte, server kiểm tra len của chunk cuối.                                                                             |
| 3.5 | Tệp 1 MiB<br>medium.bin                       | ... 1048576 bytes, 256 chunks ...<br>`MD5: C8B6665F8379688D3470CF72D5D49584`<br>`Check: Match`                                                                                           | `File size  : 1048576 bytes`<br>`MD5        : C8B6665F8379688D3470CF72D5D49584`<br>`Chunks     : 256 total, 0 duplicate, 0 out-of-order, 0 bad CRC, 0 outside window`                                  | Tệp nhị phân: không in nội dung.                                                                                                          |
| 3.6 | Tệp lớn vượt 10MB<br>large_data.bin (100 MiB) | ... 104857600 bytes, 25600 chunks ...<br>`MD5: BA08B6DD4BF5637FF79F591439826A01`<br>`Check: Match`                                                                                       | `File size  : 104857600 bytes`<br>`MD5        : BA08B6DD4BF5637FF79F591439826A01`                                                                                                                      | Không còn giới hạn dung lượng. RAM của client và server không tăng theo kích thước tệp, trên loopback không lỗi, hoàn tất trong vài giây. |
| 3.7 | Tệp không tồn tại<br>`./server.h`             | `Error: File './server.h' not found.`                                                                                                                                                    | (Không nhận yêu cầu gửi)                                                                                                                                                                               | Client kiểm tra bằng stat(), chặn ngay tại máy người dùng.                                                                                |
| 3.8 | Đường dẫn thư mục<br>/home/user/LTM           | `Error: '/home/user/LTM' is not a regular file.`                                                                                                                                         | (Không nhận yêu cầu gửi)                                                                                                                                                                               | Client kiểm tra bằng S_ISREG, từ chối thư mục.                                                                                            |
| 3.9 | Hủy chọn file<br>(nhấn Enter rỗng)            | Empty path, returning to menu.                                                                                                                                                           | (Không có)                                                                                                                                                                                             | Không nhập đường dẫn thì quay lại MENU.                                                                                                   |

### 5.4. Mất gói, hỏng gói và truyền lại

| STT | Tình huống / Đầu vào                                                   | Hiển thị tại Client                                                                                                                             | Hiển thị tại Server                                                                  | Ý nghĩa / Quy tắc kỹ thuật                                                                                                             |
| :-: | :--------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------------- | :----------------------------------------------------------------------------------- | :------------------------------------------------------------------------------------------------------------------------------------- |
| 4.1 | Mất chunk<br>`./client 127.0.0.1 5500 5`<br>gửi medium.bin             | `Check: Match`<br>`Transmissions     : 282 (retransmitted 26: 14 timeout, 12 fast retransmit)`<br>`Simulated faults  : 26 dropped, 0 corrupted` | `Chunks     : 256 total, 0 duplicate, 132 out-of-order, 0 bad CRC, 0 outside window` | Chunk đến sau chỗ mất được lưu ở bộ đệm (out-of-order > 0), ACK trùng báo chỗ thiếu, chunk mất được gửi lại bằng timeout.              |
| 4.2 | Hỏng chunk<br>`./client 127.0.0.1 5500 0 3`                            | `Check: Match`<br>`Simulated faults  : 0 dropped, N corrupted`                                                                                  | `Chunks     : 256 total, ..., N bad CRC, ...`                                        | Server loại khung sai CRC mà không ACK, số bad CRC của server bằng N của client, client gửi lại.                                       |
| 4.3 | Mất ACK<br>`./server 5500 4 3 30`<br>gửi medium.bin                    | `Check: Match`<br>`Zero-window probes: > 0`<br>`Transmissions     : ... (retransmitted ...: ... timeout ...)`                                   | `ACKs       : ... sent, M dropped (simulated)`                                       | Mất ACK làm client tưởng chunk mất nên gửi lại: server nhận chunk trùng và vẫn ACK. Mất ACK cập nhật cửa sổ được khắc phục bằng PROBE. |
| 4.4 | Lỗi tổng hợp<br>`./server 5500 8 2 5`<br>`./client 127.0.0.1 5500 3 1` | `Check: Match`<br>`Elapsed : dưới 30 s`                                                                                                         | Check bằng `cmp` file nhận với file gốc: không khác biệt                             | Mọi cơ chế hoạt động cùng lúc mà dữ liệu vẫn toàn vẹn.                                                                                 |

### 5.5. Kiểm soát luồng theo bộ đệm server

| STT | Tình huống / Đầu vào                                           | Hiển thị tại Client                                                                            | Hiển thị tại Server                                                                                             | Ý nghĩa / Quy tắc kỹ thuật                                                                                 |
| :-: | :------------------------------------------------------------- | :--------------------------------------------------------------------------------------------- | :-------------------------------------------------------------------------------------------------------------- | :--------------------------------------------------------------------------------------------------------- |
| 5.1 | Bộ đệm nhỏ, đĩa chậm<br>`./server 5500 4 10`<br>gửi medium.bin | `Check: Match`<br>`Elapsed           : ≈ 2.6 s (256 chunk × 10 ms)`<br>`Zero-window probes: 0` | `Buffer     : 4 chunks, peak 4, zero window advertised N times (N > 0)`<br>`Chunks     : ..., 0 outside window` | Tốc độ gửi bị giới hạn bởi tốc độ ghi của server, client dừng khi wnd = 0, tiếp tục khi nhận ACK cập nhật. |
| 5.2 | Bộ đệm 1 ô<br>`./server 5500 1`                                | `Check: Match`                                                                                 | `Buffer     : 1 chunks, peak 1, ...`                                                                            | Suy biến thành dừng-và-chờ (mỗi lần một chunk) nhưng vẫn đúng.                                             |
| 5.3 | Bộ đệm lớn<br>`./server 5500 256`<br>gửi large_data.bin        | `Check: Match`<br>`Throughput        : tương đương mục 3.6`                                    | `Buffer     : 256 chunks, peak ≤ 256`                                                                           | Client gửi tối đa 256 chunk chưa ACK dù server công bố cửa sổ lớn hơn.                                     |

### 5.6. Độ bền & Quản lý vòng đời tiến trình (Lifecycle & Exit)

| STT | Tình huống / Đầu vào                                                           | Hiển thị tại Client                                | Hiển thị tại Server                                                                                                         | Ý nghĩa / Quy tắc kỹ thuật                                                 |
| :-: | :----------------------------------------------------------------------------- | :------------------------------------------------- | :-------------------------------------------------------------------------------------------------------------------------- | :------------------------------------------------------------------------- |
| 6.1 | Tên file độc hại (gửi bằng script thô)<br>../../etc/evil, a/b, .., ., tên rỗng | (script in phản hồi)<br>`Error: Invalid file name` | ... -> Error: Invalid file name. Error message sent.                                                                        | Không tạo file ngoài received_files, server tiếp tục phục vụ.              |
| 6.2 | Client bị ngắt giữa chừng<br>(kill -9 khi đang gửi)                            | (Không còn)                                        | `[...] Transfer aborted at chunk 53/256: connection lost.`<br>`[...] Partial file removed.`<br>`[...] Client disconnected.` | Không để lại file dở, tiến trình con của server kết thúc, không có zombie. |
| 6.3 | Client im lặng quá 30 giây giữa giao dịch                                      | (Không phản hồi)                                   | `[...] Transfer timed out (no data for 30 s).`<br>`[...] Partial file removed.`                                             | Server không bị giữ tài nguyên mãi.                                        |
| 6.4 | Hai client đồng thời<br>A gửi large_data.bin, B gửi medium.bin                 | Cả hai: Check: Match                               | Log của hai client xen kẽ, phân biệt bằng tiền tố [IP:port]                                                                 | fork() cho mỗi client, file lưu thành hai file khác nhau theo cổng.        |
| 6.5 | Thoát chủ động<br>Chọn 3                                                       | `Connection closed. Goodbye!`<br>(thoát mã 0)      | `[127.0.0.1:34550] Client disconnected.`                                                                                    | Đóng socket, ps không còn tiến trình server ở trạng thái Z.                |
| 6.6 | Thoát bằng kết thúc stdin (EOF)<br>Ctrl+D                                      | `Connection closed. Goodbye!`<br>(thoát mã 0)      | `[127.0.0.1:34550] Client disconnected.`                                                                                    | Cho phép chạy redirect: ./client ... < input.txt.                          |

---

## 6. Yêu cầu chất lượng mã nguồn

- **Xử lý trọn vẹn luồng byte:** Các hàm `send_all()` và `recv_all()` phải xử lý đầy đủ tình huống gửi và nhận thiếu byte (partial read/write) cùng tín hiệu ngắt `EINTR`. Tuyệt đối không giả định một lần gọi `send()` tương ứng với một lần nhận `recv()`.
- **Kiểm tra chặt chẽ giá trị trả về:** Bắt buộc kiểm tra kết quả trả về của mọi lời gọi hệ thống (system call) và hàm thư viện (`socket`, `bind`, `listen`, `accept`, `connect`, `poll`, `pread`, `fopen`, `fwrite`, `malloc`). Khi phát hiện lỗi, phải in thông báo lỗi chi tiết ra màn hình bằng `perror()` hoặc `strerror(errno)`.
- **Hỗ trợ tệp 64-bit:** Kích thước file và vị trí offset trong file phải sử dụng kiểu dữ liệu 64-bit (`off_t`, `uint64_t`), biên dịch với cờ `-D_FILE_OFFSET_BITS=64`. Chỉ số chunk sử dụng kiểu `uint32_t`, đủ khả năng đánh chỉ số cho file dung lượng lên tới 16 TiB.
- **Quản lý bộ nhớ $O(1)$:** Bộ nhớ động của client không được phụ thuộc vào kích thước tệp (không cấp phát mảng chứa cả file). Bộ nhớ của server chỉ tỷ lệ thuận với số ô đệm `BufferChunks`.
- **Quản lý tài nguyên sạch sẽ:** Không để lại tiến trình ma (zombie process), không rò rỉ bộ mô tả tệp (file descriptor leaks), không rò rỉ vùng nhớ động (memory leaks). Mục tiêu `make asan` phải biên dịch được với cờ `-fsanitize=address,undefined` và toàn bộ các kịch bản kiểm thử ở Mục 5 phải chạy sạch sẽ, không sinh báo cáo lỗi từ sanitizer.
- **Chuẩn biên dịch khắt khe:** Chương trình phải biên dịch sạch (không có bất kỳ cảnh báo nào) với các cờ biên dịch:
  ```bash
  gcc -Wall -Wextra -Werror -O2 ...
  ```
- **Kiến trúc hướng sự kiện đơn luồng (Single-threaded Event-driven):** Mỗi tiến trình con chạy đơn luồng, xử lý toàn bộ các sự kiện I/O và hẹn giờ thông qua một lời gọi hàm `poll()` với timeout được tính toán từ đồng hồ đơn điệu `CLOCK_MONOTONIC`.
- **Thiết kế module hóa rõ ràng:** Phân tách rõ ràng giữa tầng khung tin mạng (`net.c`), logic nghiệp vụ server (`server.c`) và logic nghiệp vụ client (`client.c`). Mọi hằng số giao thức phải được định nghĩa tập trung trong `proto.h`, tuyệt đối không dùng số cứng (magic numbers) trong mã nguồn.

---

## 7. Thang điểm (Grading Criteria)

| STT | Hạng mục                                                                                                                            | Điểm |
| :-: | :---------------------------------------------------------------------------------------------------------------------------------- | :--: |
|  1  | Makefile, biên dịch sạch, tham số dòng lệnh, giao diện Menu đúng mẫu.                                                               | 1,0  |
|  2  | net.c: send_all/recv_all, khung tin, CRC32, Chế độ 1 hoạt động qua khung tin.                                                       | 1,5  |
|  3  | Truyền file không lỗi ở mọi kích cỡ: 0 B, 4096 B, 4097 B, 1 MiB, 100 MiB, không còn giới hạn 10MB, bộ nhớ không tăng theo file.     | 2,0  |
|  4  | Phát hiện mất và hỏng chunk, truyền lại: CRC, ACK tích lũy, bộ đệm sai thứ tự, RTO nhân đôi. Match với Loss% = 5 và Corrupt% = 3.   | 2,0  |
|  5  | Kiểm soát luồng: cửa sổ nhận, cửa sổ 0, PROBE, ACK cập nhật cửa sổ, đúng với BufferChunks từ 1 trở lên, DrainMs lớn, AckLoss% = 30. | 2,0  |
|  6  | Độ bền và chất lượng mã: tên file, ngắt giữa chừng, không zombie, đa client, -Werror, sanitizer sạch.                               | 1,0  |
|  7  | Thống kê và log đúng mẫu mục 4.                                                                                                     | 0,5  |
|     | Tổng                                                                                                                                | 10,0 |

> [!NOTE]
> **Lưu ý quan trọng về Makefile:**  
> Makefile bắt buộc phải tạo ra 2 file thực thi sau khi biên dịch với tên chính xác là `server` và `client` (không có đuôi mở rộng).
