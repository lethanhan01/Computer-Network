# BÀI TẬP TUẦN 9 – IT4062

**Hạn nộp:** cuối buổi học hiện tại, điểm cộng cho các sinh viên nộp bài đúng và sớm nhất  
**Yêu cầu nộp bài:**

- Tạo `Makefile` để biên dịch
- Đóng gói tất cả file mã nguồn và `Makefile` vào một file nén có tên theo định dạnh `HotenSV_MSSV_HW9.zip`. Ví dụ: `NguyenVanA_20161234_HW9.zip`
- Nộp bài theo quy định
- Nếu không thực hiện đúng yêu cầu sử dụng `select()` sẽ không có điểm

Tạo ra ứng dụng cung cấp mạng sử dụng TCP socket hàm `select()` với các yêu cầu sau:  
Ứng dụng hỗ trợ login/logout và gửi file cho người dùng

> [!NOTE]
> **Lưu ý đối chiếu với bộ tự chấm (`grade.py` & `HUONG_DAN_TU_CHAM.md`):**
> Tài liệu dưới đây giữ nguyên toàn bộ nội dung gốc từ `LTM_HW9_20261.docx`, trong đó có một số điểm kế thừa từ tuần trước và chưa khớp với bộ chấm:
> 1. **Chức năng:** Phần mở đầu ghi `login/logout`, nhưng nội dung chi tiết và `grade.py` chỉ kiểm thử 2 chế độ `Send any string` và `Send file content`.
> 2. **Mô hình đồng thời:** Mục 1 và bảng `1.4`, `4.3` ghi `fork()`, nhưng yêu cầu đầu bài và cổng kiểm tra `G1/G2/G3` trong `grade.py` **bắt buộc dùng `select()`/`pselect()`** trong 1 tiến trình, 1 luồng (dùng `fork()` sẽ bị 0 điểm).
> 3. **Log mẫu:** Nội dung file `sample_text.txt` trong log mẫu ghi `HW6`.

---

## 1. Phía Server

### 1.1. Khởi động

- Chạy ở số hiệu cổng bất kỳ theo tham số dòng lệnh:
  ```bash
  ./server <PortNumber>
  ```
  Ví dụ:
  ```bash
  ./server 5500
  ```
- **Kiểm tra tính hợp lệ của tham số:** nếu thiếu tham số hoặc cổng không hợp lệ (không phải số nguyên hoặc ngoài dải `1 - 65535`), in hướng dẫn cú pháp và thoát với mã lỗi khác `0`.
- Phục vụ đồng thời nhiều client bằng mô hình đa tiến trình (`fork()` cho mỗi client kết nối).

### 1.2. Xử lý dữ liệu từ Client gửi lên

- **Trường hợp 1 (Client gửi xâu ký tự):**
  - Kiểm tra xâu nhận được: xâu hợp lệ chỉ được chứa các ký tự chữ cái (`a-z`, `A-Z`) và chữ số (`0-9`).
  - Nếu xâu chứa ký tự không phải chữ cái hoặc chữ số (dấu cách, ký tự đặc biệt `@`, `#`, `$`, ...): gửi lại thông báo lỗi `Error: String contains non-alphanumeric characters` về cho client, phiên kết nối vẫn tiếp tục.
  - Nếu xâu hợp lệ: Encode xâu bằng `MD5` (In hoa). Sau đó tách kết quả băm thành hai xâu: một xâu chỉ chứa ký tự chữ cái và một xâu chỉ chứa ký tự chữ số.
  - Hiển thị trên màn hình server: xâu nhận được, mã MD5, xâu chữ cái và xâu chữ số.
  - Gửi 2 xâu này về cho client bằng hai lần gọi hàm gửi riêng biệt (`send`) để client đối chiếu.
- **Trường hợp 2 (Client gửi tệp):**
  - Lưu file nhận được vào thư mục `received_files/` theo định dạng:
    ```text
    received_files/<IP>_<port>_<original_filename>
    ```
    _(Ví dụ: `received_files/127.0.0.1_50998_sample_text.txt`)_.
  - Hiển thị trên màn hình server:
    - Đường dẫn lưu: `Saved at : received_files/<IP>_<port>_<original_filename>`
    - Kích thước: `File size : <size> bytes`
    - Nếu là file text: hiển thị toàn bộ nội dung file trên màn hình server.
    - Hiển thị mã băm MD5 của file.
  - Gửi lại mã MD5 của file (In hoa, không tách xâu) về cho client để đối chiếu tính toàn vẹn.

---

## 2. Client

### 2.1. Kết nối

- Khởi động với tham số dòng lệnh địa chỉ IP và số hiệu cổng của server:
  ```bash
  ./client IPAddress PortNumber
  ```
  Ví dụ:
  ```bash
  ./client 127.0.0.1 5500
  ```
- Kiểm tra IP và cổng hợp lệ; báo lỗi nếu không kết nối được tới server.

### 2.2. Giao diện Menu

```text
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice:
```

### 2.3. Các chức năng

- **Chức năng Chế độ 1 (`Send any string`):**
  - Cho phép người dùng nhập xâu bất kỳ từ bàn phím và gửi cho server.
  - Lặp lại liên tục cho tới khi người dùng nhập xâu rỗng (nhấn Enter) thì quay lại `MENU`.
  - Nhận phản hồi từ server:
    - Nếu server báo lỗi: in thông báo lỗi.
    - Nếu server trả về 2 xâu: in xâu chữ cái (`Letters: ...`) và xâu chữ số (`Digits: ...`).
  - Client cũng tự tính MD5 cục bộ của xâu, tách chữ/số và đối chiếu: in `Check: Match` nếu trùng khớp, ngược lại in `Check: Mismatch`.
- **Chức năng Chế độ 2 (`Send file content`):**
  - Nhập đường dẫn tệp trong máy từ bàn phím.
  - Kiểm tra tệp phía client: tệp có tồn tại không? Có đúng là tệp thông thường không (`S_ISREG`)? Kích thước có dưới 10MB không?
  - Đọc nội dung tệp (`fread`) và gửi dần (`send`) theo từng khối (chunk 8KB) lên server.
  - Nhận mã băm MD5 server trả về, so sánh với mã băm do client tự băm từ file gốc: in `Check: Match` nếu toàn vẹn, ngược lại in `Check: Mismatch`. Sau đó quay lại `MENU`.
- **Chức năng Thoát (Chọn `3` hoặc `EOF`):**
  - Đóng kết nối TCP và thoát chương trình với mã lỗi `0` (`exit code 0`).

---

## 3. Log mẫu thực tế (Sample Output)

### 3.1. Server Log

```text
TCP server started at port 5500. Waiting for clients...
[127.0.0.1:50998] Client connected.
[127.0.0.1:50998] Received string: "hust"
    MD5          : E5F981B4FA005CB38EA23777166BC34B
    Letters      : EFBFACBEABCB
    Digits       : 59814005382377716634
[127.0.0.1:50998] Received string: "Ab15CD$"
    -> Error: String contains non-alphanumeric characters. Error message sent.
[127.0.0.1:50998] Received file: "sample_text.txt"
    Saved at     : received_files/127.0.0.1_50998_sample_text.txt
    File size    : 130 bytes
    ----------------------- FILE CONTENT -----------------------
Hello! This is a sample text file for HW6 - IT4062.
TCP Socket Network Programming - File Transfer.
Line 3: 0123456789 ABCDEFGHIJ
    ----------------------- END CONTENT ------------------------
    MD5          : 575D5A537A860877D481B00CDAAAD975
[127.0.0.1:50998] Received file: "server"
    Saved at     : received_files/127.0.0.1_50998_server
    File size    : 35096 bytes
    MD5          : 32A4FE8205C8EFDAA8D003CBB13532A1
[127.0.0.1:50998] Client disconnected.
```

### 3.2. Client Log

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
Sent 130 bytes of file 'sample_text.txt' to server.
MD5: 575D5A537A860877D481B00CDAAAD975
Check: Match

MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice: 3
Connection closed. Goodbye!
```

---

## 4. Gợi ý & Lưu ý

### 4.1. Gợi ý

- Có thể đọc nội dung file và `send` dần đến phía server
- Có thể sử dụng `fread`, `fwrite`

### 4.2. Lưu ý

- Tạo `Makefile` với tên file thực thi sau khi biên dịch là `server` và `client`

---

## 5. Bảng mô tả chi tiết hành vi chương trình

### 5.1. Khởi động & Xử lý tham số dòng lệnh (Command Line Arguments)

| STT | Tính năng / Kịch bản | Đầu vào (Command / Input) | Phản hồi tại Client (Client Output) | Phản hồi tại Server (Server Output) | Ý nghĩa / Quy tắc kỹ thuật |
| :-: | :--- | :--- | :--- | :--- | :--- |
| 1.1 | Khởi động Server thành công | `./server 5000` | (Chưa kết nối) | `TCP server started at port 5000. Waiting for clients...` | Mở socket TCP, bind cổng 5000, chuyển sang trạng thái listen. |
| 1.2 | Server thiếu tham số | `./server` | (Không áp dụng) | `Usage: ./server PortNumber`<br>`Example: ./server 5500` (mã lỗi ≠ 0) | Bắt lỗi thiếu số hiệu cổng dòng lệnh. |
| 1.3 | Server cổng không hợp lệ | `./server abc` hoặc `./server 99999` | (Không áp dụng) | `Error: Invalid port number '...' (must be 1 - 65535)` (mã lỗi ≠ 0) | Cổng phải là số nguyên trong dải `1 - 65535`. |
| 1.4 | Kết nối Client thành công | `./client 127.0.0.1 5000` | In `MENU` (`1. Send any string`, `2. Send file content`, `3. Exit`) | `[127.0.0.1:50998] Client connected.` | Thiết lập bắt tay 3 bước TCP; Server `fork()` tiến trình con phục vụ riêng. |
| 1.5 | Client sai tham số / cổng | `./client` hoặc `./client 127.0.0.1 abc` | `Usage: ./client IPAddress PortNumber` (mã lỗi ≠ 0) | (Không có kết nối) | Bắt lỗi tham số phía Client trước khi tạo socket. |
| 1.6 | Client không kết nối được | `./client 127.0.0.1 59999` (cổng chưa mở) | `connect: Connection refused` (mã lỗi ≠ 0) | (Không có) | Bắt lỗi khi server chưa bật hoặc sai cổng. |

### 5.2. Chế độ 1: Gửi xâu ký tự bất kỳ (Send any string)

Người dùng chọn `1` tại Menu, lặp lại cho tới khi nhập xâu rỗng (nhấn Enter).

| STT | Tính năng / Kịch bản | Người dùng nhập (Client Input) | Hiển thị tại Client (Client Output) | Hiển thị tại Server (Server Output) | Ý nghĩa & Quy tắc đối chiếu |
| :-: | :--- | :--- | :--- | :--- | :--- |
| 2.1 | Xâu chữ thường | `hust` | `Letters: EFBFACBEABCB`<br>`Digits : 59814005382377716634`<br>`Check : Match` | `[127.0.0.1:50998] Received string: "hust"`<br>`MD5 : E5F981B4FA005CB38EA23777166BC34B`<br>`Letters : EFBFACBEABCB`<br>`Digits : 59814005382377716634` | Server băm MD5 in hoa, tách 2 xâu và gửi về qua 2 lệnh `send` riêng biệt. Client tự băm đối chiếu `Match`. |
| 2.2 | Xâu hỗn hợp chữ hoa / thường | `Hi` | `Letters: CAFEEFAEDFC`<br>`Digits : 152989398789625206918`<br>`Check : Match` | `[127.0.0.1:50998] Received string: "Hi"`<br>`MD5 : C1AF5E29E89F3A98ED789625206FC918`<br>`Letters : CAFEEFAEDFC`<br>`Digits : 152989398789625206918` | Phân biệt chữ hoa / thường, băm chuẩn MD5. |
| 2.3 | Xâu cả chữ và số | `1a2b3cd` | `Letters: BEBFBCCFCBBDF`<br>`Digits : 2731308865246901993`<br>`Check : Match` | `[127.0.0.1:50998] Received string: "1a2b3cd"`<br>`MD5 : 2B7E3B1FB3C0C8F86C5246B901B99DF3`<br>`Letters : BEBFBCCFCBBDF`<br>`Digits : 2731308865246901993` | Xâu alphanumeric chuẩn. |
| 2.4 | Xâu chỉ chứa chữ số | `123456` | `Letters: EFEFEB`<br>`Digits : 10ADC3949BA59ABBE56E057F20F883E`<br>`Check : Match` | `[127.0.0.1:50998] Received string: "123456"`<br>`MD5 : E10ADC3949BA59ABBE56E057F20F883E`<br>`Letters : EFEFEB`<br>`Digits : 10ADC3949BA59ABBE56E057F20F883E` | Tách đúng xâu chỉ chứa chữ số. |
| 2.5 | Xâu có ký tự đặc biệt (Lỗi) | `Ab15CD$` | `Error: String contains non-alphanumeric characters` | `[127.0.0.1:50998] Received string: "Ab15CD$"`<br>`-> Error: String contains non-alphanumeric characters. Error message sent.` | Có ký tự `$`. Server từ chối tính MD5, gửi mã lỗi, phiên làm việc không bị ngắt. |
| 2.6 | Xâu có dấu cách (Lỗi) | `hello world` | `Error: String contains non-alphanumeric characters` | `[127.0.0.1:50998] Received string: "hello world"`<br>`-> Error: String contains non-alphanumeric characters. Error message sent.` | Dấu cách không phải chữ/số, bị từ chối. |
| 2.7 | Kết thúc Chế độ 1 | (Nhấn Enter xâu rỗng) | Quay lại `MENU` chính | (Duy trì kết nối TCP) | Dòng rỗng là tín hiệu kết thúc Chế độ 1. |

### 5.3. Chế độ 2: Gửi nội dung tệp (Send file content)

Người dùng chọn `2` tại Menu, sau đó nhập đường dẫn tệp trong máy.

| STT | Loại tệp / Tình huống | Đường dẫn nhập (Client Input) | Hiển thị tại Client (Client Output) | Hiển thị & Xử lý tại Server (Server Output) | Ý nghĩa / Quy tắc kỹ thuật |
| :-: | :--- | :--- | :--- | :--- | :--- |
| 3.1 | File Text nhỏ<br>(`sample_text.txt` - 130 B) | `sample_text.txt` | `Sent 130 bytes of file 'sample_text.txt' to server.`<br>`MD5: 575D5A537A860877D481B00CDAAAD975`<br>`Check: Match` | `[127.0.0.1:50998] Received file: "sample_text.txt"`<br>`Saved at : received_files/127.0.0.1_50998_sample_text.txt`<br>`File size : 130 bytes`<br>`----------------------- FILE CONTENT -----------------------`<br>`Hello! This is a sample text file for HW6...`<br>`----------------------- END CONTENT ------------------------`<br>`MD5 : 575D5A537A860877D481B00CDAAAD975` | Tệp text: in nội dung ra màn hình server, lưu vào `received_files/<IP>_<port>_<name>`, trả MD5 đối chiếu `Match`. |
| 3.2 | File Mã nguồn Text<br>(`server.c` - 12335 B) | `server.c` | `Sent 12335 bytes of file 'server.c' to server.`<br>`MD5: F8095F4F403C797A8E20C5A456E632D5`<br>`Check: Match` | `[127.0.0.1:50998] Received file: "server.c"`<br>`Saved at : received_files/127.0.0.1_50998_server.c`<br>`File size : 12335 bytes`<br>`--- FILE CONTENT ---`<br>`(Toàn bộ mã nguồn server.c)`<br>`--- END CONTENT ---`<br>`MD5 : F8095F4F403C797A8E20C5A456E632D5` | Kiểm tra nội dung text nhiều dòng và ký tự C chuẩn. |
| 3.3 | File Nhị phân (Binary)<br>(`./server` - 35096 B) | `./server` | `Sent 35096 bytes of file 'server' to server.`<br>`MD5: 13484D7A50EA818E4AEBAB172342CDAA`<br>`Check: Match` | `[127.0.0.1:50998] Received file: "server"`<br>`Saved at : received_files/127.0.0.1_50998_server`<br>`File size : 35096 bytes`<br>`MD5 : 13484D7A50EA818E4AEBAB172342CDAA` | File nhị phân: Không in nội dung nhị phân ra màn hình; lưu file toàn vẹn; trả MD5 khớp 100%. |
| 3.4 | File nhị phân lớn<br>(~9.5 MB) | `large_data.bin` | `Sent 9961472 bytes of file 'large_data.bin' to server.`<br>`MD5: <HASH_9_5MB>`<br>`Check: Match` | `[127.0.0.1:50998] Received file: "large_data.bin"`<br>`Saved at : received_files/127.0.0.1_50998_large_data.bin`<br>`File size : 9961472 bytes`<br>`MD5 : <HASH_9_5MB>` | Đọc bằng `fread` và `send` theo từng khối 8KB; không tràn bộ nhớ; toàn vẹn dữ liệu TCP stream. |
| 3.5 | Tệp không tồn tại (Lỗi) | `./server.h` | `Error: File './server.h' not found.` | (Không nhận yêu cầu gửi) | Client kiểm tra bằng `stat()`, chặn ngay tại máy người dùng. |
| 3.6 | Đường dẫn thư mục (Lỗi) | `/home/nqkpr/LTM` | `Error: '/home/nqkpr/LTM' is not a regular file.` | (Không nhận yêu cầu gửi) | Client kiểm tra bằng `S_ISREG`, từ chối thư mục. |
| 3.7 | Tệp vượt quá 10MB (Lỗi) | `file_10mb.bin` (≥ 10MB) | `Error: File size must be less than 10MB.` | (Không nhận yêu cầu gửi) | Giới hạn dung lượng theo đúng đề bài (chỉ cho phép tệp dưới 10MB). |
| 3.8 | Hủy chọn file | (Nhấn Enter rỗng) | `Empty path, returning to menu.` | (Không có) | Người dùng không nhập đường dẫn thì quay lại `MENU`. |

### 5.4. Thoát ứng dụng & Quản lý vòng đời tiến trình (Lifecycle & Exit)

| STT | Thao tác | Đầu vào (Input) | Hiển thị tại Client | Phản hồi tại Server | Ý nghĩa kỹ thuật |
| :-: | :--- | :--- | :--- | :--- | :--- |
| 4.1 | Thoát chủ động qua Menu | Chọn `3` | `Connection closed. Goodbye!` (thoát mã 0) | `[127.0.0.1:50998] Client disconnected.` | Đóng `sockfd`, giải phóng tiến trình con phía server qua `SIGCHLD`. |
| 4.2 | Thoát bằng kết thúc stdin (EOF) | Nhấn `Ctrl+D` | `Connection closed. Goodbye!` (thoát mã 0) | `[127.0.0.1:50998] Client disconnected.` | Cho phép chạy redirect script mẫu: `./client ... < sample_input.txt`. |
| 4.3 | Đa client đồng thời (Concurrency) | Client A đang kết nối giữ Menu; Client B mở kết nối mới và gửi dữ liệu | Client B chạy và nhận phản hồi bình thường | Phục vụ Client B song song mà không phải chờ Client A ngắt kết nối | Server dùng mô hình `fork()` đa tiến trình, không bị nghẽn (non-blocking giữa các client). |
