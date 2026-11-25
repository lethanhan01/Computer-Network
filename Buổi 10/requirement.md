# BÀI TẬP TUẦN 10 - IT4062

**Hạn nộp:** cuối buổi học hiện tại, điểm cộng cho các sinh viên nộp bài đúng và sớm nhất

**Yêu cầu nộp bài:**

- Tạo Makefile để biên dịch
- Đóng gói tất cả file mã nguồn và Makefile vào một file nén có tên theo định dạnh `HotenSV_MSSV_HW10.zip`. Ví dụ: `NguyenVanA_20161234_HW10.zip`
- Nộp bài theo quy định s
- Nếu không thực hiện đúng yêu cầu sử dụng `poll()` sẽ không có điểm

Tạo ra ứng dụng cung cấp mạng sử dụng TCP socket hàm `poll()` với các yêu cầu sau:
Ứng dụng hỗ trợ login/logout và gửi file cho người dùng

## 1. Phía Server

### Khởi động:

- Chạy ở số hiệu cổng bất kỳ theo tham số dòng lệnh:
  ```bash
  ./server <PortNumber>
  ```
  Ví dụ: `./server 5500`
- Kiểm tra tính hợp lệ của tham số: nếu thiếu tham số hoặc cổng không hợp lệ (không phải số nguyên hoặc ngoài dải `1 - 65535`), in hướng dẫn cú pháp và thoát với mã lỗi khác 0.
- Phục vụ **đồng thời nhiều client** bằng mô hình đa tiến trình (`fork()` cho mỗi client kết nối).

### Xử lý dữ liệu từ Client gửi lên:

#### Trường hợp 1 (Client gửi xâu ký tự):

- Kiểm tra xâu nhận được: xâu hợp lệ **chỉ được chứa các ký tự chữ cái (`a-z`, `A-Z`) và chữ số (`0-9`)**.
- Nếu xâu chứa ký tự không phải chữ cái hoặc chữ số (dấu cách, ký tự đặc biệt `@`, `#`, `$`, ...): gửi lại thông báo lỗi `Error: String contains non-alphanumeric characters` về cho client, phiên kết nối vẫn tiếp tục.
- Nếu xâu hợp lệ: Encode xâu bằng **MD5 (In hoa)**. Sau đó tách kết quả băm thành hai xâu: một xâu chỉ chứa ký tự chữ cái và một xâu chỉ chứa ký tự chữ số.
- Hiển thị trên màn hình server: xâu nhận được, mã MD5, xâu chữ cái và xâu chữ số.
- Gửi 2 xâu này về cho client bằng **hai lần gọi hàm gửi riêng biệt** (`send`) để client đối chiếu.

#### Trường hợp 2 (Client gửi tệp):

- Lưu file nhận được vào thư mục `received_files/` theo định dạng:`received_files/<IP>_<port>_<original_filename>` (Ví dụ: `received_files/127.0.0.1_50998_sample_text.txt`).
- Hiển thị trên màn hình server:
  - Đường dẫn lưu: `Saved at : received_files/<IP>_<port>_<original_filename>`
  - Kích thước: `File size : <size> bytes`
  - Nếu là **file text**: hiển thị toàn bộ nội dung file trên màn hình server.
  - Hiển thị mã băm MD5 của file.
- Gửi lại mã **MD5 của file (In hoa, không tách xâu)** về cho client để đối chiếu tính toàn vẹn.

## 2. Client:

### Kết nối:

- Khởi động với tham số dòng lệnh địa chỉ IP và số hiệu cổng của server:
  ```text
  ./client IPAddress PortNumber
  ```
  Ví dụ: `./client 127.0.0.1 5500`
- Kiểm tra IP và cổng hợp lệ; báo lỗi nếu không kết nối được tới server.

### Giao diện Menu:

```text
MENU
-----------------------------------
1. Send any string
2. Send file content
3. Exit
Your choice:
```

### Chức năng Chế độ 1 (Send any string):

- Cho phép người dùng nhập xâu bất kỳ từ bàn phím và gửi cho server.
- Lặp lại liên tục cho tới khi người dùng **nhập xâu rỗng (nhấn Enter)** thì quay lại MENU.
- Nhận phản hồi từ server:
  - Nếu server báo lỗi: in thông báo lỗi.
  - Nếu server trả về 2 xâu: in xâu chữ cái (`Letters: ...`) và xâu chữ số (`Digits: ...`).
- Client cũng tự tính MD5 cục bộ của xâu, tách chữ/số và đối chiếu: in `Check: Match` nếu trùng khớp, ngược lại in `Check: Mismatch`.

### Chức năng Chế độ 2 (Send file content):

- Nhập đường dẫn tệp trong máy từ bàn phím.
- Kiểm tra tệp phía client: tệp có tồn tại không? Có đúng là tệp thông thường không (`S_ISREG`)? Kích thước có **dưới 10MB** không?
- Đọc nội dung tệp (`fread`) và gửi dần (`send`) theo từng khối (chunk 8KB) lên server.
- Nhận mã băm MD5 server trả về, so sánh với mã băm do client tự băm từ file gốc: in `Check: Match` nếu toàn vẹn, ngược lại in `Check: Mismatch`. Sau đó quay lại MENU.

### Chức năng Thoát (Chọn `3` hoặc `EOF`):

- Đóng kết nối TCP và thoát chương trình với mã lỗi 0 (exit code 0).
