# BÀI TẬP TUẦN 6 – IT4062

**Hạn nộp:** cuối buổi học hiện tại, điểm cộng cho các sinh viên nộp bài đúng và sớm nhất  
**Yêu cầu nộp bài:**

- Tạo Makefile để biên dịch
- Đóng gói tất cả file mã nguồn và Makefile vào một file nén có tên theo định dạng `HotenSV_MSSV_HW6.zip`. Ví dụ: `NguyenVanA_20161234_HW6.zip`
- Nộp bài theo quy định

Tạo ra ứng dụng cung cấp mạng sử dụng TCP socket với các yêu cầu sau:

---

## 1. Phía Server

### 1.1. Khởi động & Tham số dòng lệnh
- Chạy ở số hiệu cổng bất kỳ theo tham số dòng lệnh:
  ```bash
  ./server <PortNumber>
  ```
  Ví dụ:
  ```bash
  ./server 5500
  ```
- **Kiểm tra tính hợp lệ của tham số:** Nếu thiếu tham số hoặc cổng không hợp lệ (không phải số nguyên hoặc ngoài dải `1 - 65535`), in hướng dẫn cú pháp và thoát với mã lỗi khác 0.
- **Mô hình phục vụ đồng thời:** Phục vụ đồng thời nhiều client bằng mô hình đa tiến trình (`fork()` cho mỗi client kết nối).

### 1.2. Xử lý dữ liệu từ Client gửi lên
- **Trường hợp 1 (Client gửi xâu ký tự):**
  - **Kiểm tra xâu nhận được:** Xâu hợp lệ chỉ được chứa các ký tự chữ cái (`a-z`, `A-Z`) và chữ số (`0-9`).
  - **Xử lý xâu không hợp lệ:** Nếu xâu chứa ký tự không phải chữ cái hoặc chữ số (dấu cách, ký tự đặc biệt `@`, `#`, `$`, ...): gửi lại thông báo lỗi `Error: String contains non-alphanumeric characters` về cho client, phiên kết nối vẫn tiếp tục.
  - **Xử lý xâu hợp lệ:** Encode xâu bằng `MD5` (In hoa). Sau đó tách kết quả băm thành hai xâu: một xâu chỉ chứa ký tự chữ cái và một xâu chỉ chứa ký tự chữ số.
  - **Hiển thị trên màn hình server:** Xâu nhận được, mã MD5, xâu chữ cái và xâu chữ số.
  - **Gửi phản hồi:** Gửi 2 xâu này về cho client bằng hai lần gọi hàm gửi riêng biệt (`send`) để client đối chiếu.
- **Trường hợp 2 (Client gửi tệp):**
  - **Lưu file nhận được:** Lưu file nhận được vào thư mục `received_files/` theo định dạng:
    ```text
    received_files/<IP>_<port>_<original_filename>
    ```
    *(Ví dụ: `received_files/127.0.0.1_50998_sample_text.txt`)*.
  - **Hiển thị trên màn hình server:**
    - Đường dẫn lưu: `Saved at : received_files/<IP>_<port>_<original_filename>`
    - Kích thước: `File size : <size> bytes`
    - Nếu là file text: hiển thị toàn bộ nội dung file trên màn hình server.
    - Hiển thị mã băm MD5 của file.
  - **Gửi phản hồi:** Gửi lại mã MD5 của file (In hoa, không tách xâu) về cho client để đối chiếu tính toàn vẹn.

---

## 2. Phía Client

### 2.1. Kết nối & Tham số dòng lệnh
- Khởi động với tham số dòng lệnh địa chỉ IP và số hiệu cổng của server:
  ```bash
  ./client <IPAddress> <PortNumber>
  ```
  Ví dụ:
  ```bash
  ./client 127.0.0.1 5500
  ```
- **Kiểm tra tham số:** Kiểm tra IP và cổng hợp lệ; báo lỗi nếu không kết nối được tới server.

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
- **Chức năng Chế độ 1 (`Send any string`):**
  - Cho phép người dùng nhập xâu bất kỳ từ bàn phím và gửi cho server.
  - Lặp lại liên tục cho tới khi người dùng nhập xâu rỗng (nhấn Enter) thì quay lại MENU.
  - Nhận phản hồi từ server:
    - Nếu server báo lỗi: in thông báo lỗi.
    - Nếu server trả về 2 xâu: in xâu chữ cái (`Letters: ...`) và xâu chữ số (`Digits: ...`).
  - Client cũng tự tính MD5 cục bộ của xâu, tách chữ/số và đối chiếu: in `Check: Match` nếu trùng khớp, ngược lại in `Check: Mismatch`.
- **Chức năng Chế độ 2 (`Send file content`):**
  - Nhập đường dẫn tệp trong máy từ bàn phím.
  - Kiểm tra tệp phía client: tệp có tồn tại không? Có đúng là tệp thông thường không (`S_ISREG`)? Kích thước có dưới 10MB không?
  - Đọc nội dung tệp (`fread`) và gửi dần (`send`) theo từng khối (chunk 8KB) lên server.
  - Nhận mã băm MD5 server trả về, so sánh với mã băm do client tự băm từ file gốc: in `Check: Match` nếu toàn vẹn, ngược lại in `Check: Mismatch`. Sau đó quay lại MENU.
- **Chức năng Thoát (Chọn `3` hoặc `EOF`):**
  - Đóng kết nối TCP và thoát chương trình với mã lỗi 0 (`exit code 0`).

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
    Saved at    : received_files/127.0.0.1_50998_sample_text.txt
    File size   : 130 bytes
    ----------------------- FILE CONTENT -----------------------
Hello! This is a sample text file for HW6 - IT4062.
TCP Socket Network Programming - File Transfer.
Line 3: 0123456789 ABCDEFGHIJ
    ----------------------- END CONTENT ------------------------
    MD5         : 575D5A537A860877D481B00CDAAAD975
[127.0.0.1:50998] Received file: "server"
    Saved at    : received_files/127.0.0.1_50998_server
    File size   : 35096 bytes
    MD5         : 32A4FE8205C8EFDAA8D003CBB13532A1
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
Your choice: 2
Enter file path: non_existent.txt
Error: File 'non_existent.txt' not found.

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
- Có thể đọc nội dung file và send dần đến phía server.
- Có thể sử dụng `fread`, `fwrite`.

### 4.2. Lưu ý
- Tạo Makefile với tên file thực thi sau khi biên dịch là `server` và `client`.
