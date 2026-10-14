# BÀI TẬP TUẦN 5 – IT4062

**Hạn nộp:** cuối buổi học hiện tại, điểm cộng cho các sinh viên nộp bài đúng và sớm nhất  
**Yêu cầu nộp bài:**

- Tạo Makefile để biên dịch
- Đóng gói tất cả file mã nguồn và Makefile vào một file nén có tên theo định dạng `HotenSV_MSSV_HW5.zip`. Ví dụ: `NguyenVanA_20161234_HW5.zip`
- Nộp bài theo quy định

Tạo ra ứng dụng cung cấp mạng sử dụng UDP socket với các yêu cầu sau, sử dụng file `account.txt` ở HW1

---

## a) Phía Server

- **Cú pháp khởi động:**
  ```bash
  ./server <PortNumber>
  ```
  Ví dụ:
  ```bash
  ./server 5500
  ```
- **Kiểm tra tham số:** Nếu thiếu cổng hoặc số hiệu cổng không hợp lệ (không thuộc khoảng 1 - 65535), thông báo hướng dẫn sử dụng và thoát với mã lỗi khác 0.
- **Cơ sở dữ liệu tài khoản:** Sử dụng file `account.txt` (nằm cùng thư mục chạy Server). Mỗi dòng có định dạng:
  ```text
  <username> <password> <status>
  ```
  Trong đó:
  - `status = 1`: Tài khoản đang hoạt động bình thường (**Active**).
  - `status = 0`: Tài khoản bị khóa hoặc chưa kích hoạt (**Blocked / Not activated**).
- **Hỗ trợ phục vụ đồng thời nhiều Client (Multi-client Concurrency):**
  - Server phải có khả năng tiếp nhận và phản hồi gói tin từ nhiều Client cùng lúc qua UDP.
  - Phân biệt phiên của từng Client dựa trên địa chỉ `struct sockaddr_in` (IP và Ephemeral Port gửi đến).
  - Mỗi Client duy trì một trạng thái phiên độc lập (ví dụ: Client A đang chờ mật khẩu, Client B đã đăng nhập thành công và đang gửi chuỗi mã hóa, Client C vừa ngắt kết nối...).
- **Xử lý đăng nhập:**
  - Khi Client gửi `username`: Server ghi nhận phiên và phản hồi yêu cầu mật khẩu: `Insert password`.
  - Khi Client gửi `password`:
    - Nếu đúng mật khẩu và tài khoản đang hoạt động (`status = 1`): Phản hồi `OK` và chuyển phiên sang trạng thái đã đăng nhập. Reset số lần nhập sai về 0.
    - Nếu đúng mật khẩu nhưng tài khoản có `status = 0`: Phản hồi `Account not ready`.
    - Nếu sai mật khẩu: Tăng số lần nhập sai của tài khoản đó thêm 1.
      - Nếu số lần sai liên tiếp `< 3`: Phản hồi `Not OK`.
      - Nếu số lần sai liên tiếp **đạt 3 lần**: Tự động chuyển `status` của tài khoản thành `0` (bị khóa), **ghi đè cập nhật lại file `account.txt`** và phản hồi `Account is blocked`.
- **Xử lý sau khi đăng nhập (Mã hóa mật khẩu SHA-256):**
  - Sau khi nhận `OK`, Client gửi các chuỗi ký tự mật khẩu mới để Server mã hóa.
  - **Kiểm tra tính hợp lệ:** Chuỗi chỉ được chứa các ký tự chữ cái và chữ số (`[a-zA-Z0-9]`).
    - Nếu chứa ký tự đặc biệt (như `$`, `@`, `#`, khoảng trắng...): Phản hồi `Error`.
    - Nếu hợp lệ: Server tính toán mã băm **SHA-256** của chuỗi và phản hồi lại xâu hexa 64 ký tự viết thường (lowercase hex string).
- **Xử lý đăng xuất / Thoát:**
  - Khi nhận chuỗi `bye` hoặc chuỗi rỗng từ Client đã đăng nhập: Phản hồi `Goodbye <username>` và chuyển phiên của Client đó về trạng thái chưa đăng nhập.

---

## b) Phía Client

- **Cú pháp khởi động:**
  ```bash
  ./client <IPAddress> <PortNumber>
  ```
  Ví dụ:
  ```bash
  ./client 127.0.0.1 5500
  ```
- **Kiểm tra tham số:** Báo lỗi và thoát mã khác 0 nếu thiếu tham số, IP sai định dạng hoặc Port không hợp lệ.
- **Trước đăng nhập:**
  1. Cho phép người dùng nhập `username` từ bàn phím và gửi lên Server.
  2. Nhận và hiển thị phản hồi từ Server (thông điệp `Insert password`).
  3. Cho phép người dùng nhập `password` và gửi lên Server.
  4. Nhận và hiển thị kết quả xác thực (`OK`, `Not OK`, `Account is blocked`, `Account not ready`).
  5. Nếu nhận được `OK`: Chuyển sang trạng thái đã đăng nhập. Nếu chưa `OK`: Tiếp tục vòng lặp cho phép người dùng đăng nhập lại.
- **Sau khi đăng nhập:**
  1. Cho phép người dùng nhập chuỗi ký tự (mật khẩu mới) từ bàn phím và gửi lên Server.
  2. Nhận kết quả từ Server (mã hash SHA-256 hoặc `Error`) và hiển thị ra màn hình.
  3. Vòng lặp tiếp diễn liên tục cho tới khi người dùng **nhập xâu rỗng (ấn Enter ngay)** hoặc nhập lệnh `bye`.
  4. Khi thoát: Gửi thông điệp ngắt phiên lên Server, nhận và hiển thị `Goodbye <username>` và kết thúc chương trình an toàn (mã thoát 0).

---

## c) Bảng kịch bản Input / Output theo từng ngữ cảnh

- **Dữ liệu file `account.txt` ban đầu:**
  ```text
  hust hust123 1
  soict soict123 0
  admin admin123 1
  guest guest123 1
  ```

### Ngữ cảnh 1: Đăng nhập & Xác thực tài khoản (Trước khi đăng nhập)

| Trường hợp                                            | Thao tác người dùng nhập (Input)                                                                            | Phản hồi hệ thống hiển thị (Output)                                                                         | Ý nghĩa / Hành vi hệ thống                                                                           |
| :---------------------------------------------------- | :---------------------------------------------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------- | :--------------------------------------------------------------------------------------------------- |
| **1.1. Đăng nhập đúng (Active)**                      | 1. Nhập username: `hust`<br>2. Nhập password: `hust123`                                                     | `Insert password`<br>`OK`                                                                                   | Mật khẩu khớp, tài khoản `status = 1`. Đăng nhập thành công, chuyển sang trạng thái đã đăng nhập.    |
| **1.2. Đăng nhập sai mật khẩu (Lần 1)**               | 1. Nhập username: `hust`<br>2. Nhập password: `hust12`                                                      | `Insert password`<br>`Not OK`                                                                               | Sai mật khẩu lần 1. Đếm `failed = 1`. Vẫn ở trạng thái chưa đăng nhập.                               |
| **1.3. Đăng nhập sai liên tiếp 3 lần**                | 1. Nhập `hust` / `hust12` (lần 1)<br>2. Nhập `hust` / `hust12` (lần 2)<br>3. Nhập `hust` / `Hust12` (lần 3) | `Insert password`<br>`Not OK`<br>`Insert password`<br>`Not OK`<br>`Insert password`<br>`Account is blocked` | Đạt ngưỡng sai 3 lần liên tiếp: Khóa tài khoản `hust`, cập nhật `status = 0` vào file `account.txt`. |
| **1.4. Đăng nhập tài khoản bị khóa / chưa kích hoạt** | 1. Nhập username: `soict`<br>2. Nhập password: `soict123` (hoặc `Soict123`)                                 | `Insert password`<br>`Account not ready`                                                                    | Tài khoản tồn tại nhưng `status = 0`, không cho phép đăng nhập.                                      |
| **1.5. Đăng nhập tài khoản không tồn tại**            | 1. Nhập username: `unknown`<br>2. Nhập password: `123456`                                                   | `Insert password`<br>`Not OK`                                                                               | Tài khoản không có trong file `account.txt`.                                                         |

### Ngữ cảnh 2: Mã hóa Mật khẩu SHA-256 & Lọc ký tự (Sau khi đăng nhập thành công)

_(Giả sử người dùng vừa đăng nhập thành công với tài khoản `hust`)_

| Trường hợp                         | Chuỗi người dùng nhập (Input) | Phản hồi từ Server (Output)                                        | Ý nghĩa / Quy tắc kiểm tra                                         |
| :--------------------------------- | :---------------------------- | :----------------------------------------------------------------- | :----------------------------------------------------------------- |
| **2.1. Chuỗi gồm cả chữ và số**    | `1a2b3cd`                     | `fdef822088214fe045b7bccaabe13faaffcb2e107f13c55bd22ba78bc1a87f20` | Hợp lệ (Alphanumeric). Server tính và trả về mã băm SHA-256 chuẩn. |
| **2.2. Chuỗi chỉ gồm chữ số**      | `123`                         | `a665a45920422f9d417e4867efdc4fb8a04a1f3fff1fa07e998e86f7f7a27ae3` | Hợp lệ. Server trả về SHA-256 của `123`.                           |
| **2.3. Chuỗi chỉ gồm chữ cái**     | `abcd`                        | `88d4266fd4e6338d13b845fcf289579d209c897823b9217da3e161936f031589` | Hợp lệ. Server trả về SHA-256 của `abcd`.                          |
| **2.4. Chuỗi chứa ký tự đặc biệt** | `Ab15CD$`                     | `Error`                                                            | **Không hợp lệ** do có ký tự `$`. Server từ chối và gửi `Error`.   |
| **2.5. Chuỗi chứa khoảng trắng**   | `hust 2026`                   | `Error`                                                            | **Không hợp lệ** do có dấu cách. Server từ chối và gửi `Error`.    |

### Ngữ cảnh 3: Đăng xuất & Kết thúc phiên làm việc

| Trường hợp                     | Hành động người dùng (Input) | Kết quả hiển thị (Output) | Trạng thái Client                                                                                 |
| :----------------------------- | :--------------------------- | :------------------------ | :------------------------------------------------------------------------------------------------ |
| **3.1. Nhập lệnh `bye`**       | `bye`                        | `Goodbye hust`            | Client gửi lệnh ngắt phiên, nhận lời chào và thoát an toàn (exit 0).                              |
| **3.2. Nhập xâu rỗng (Enter)** | `[Ấn phím Enter ngay]`       | `Goodbye hust`            | Thỏa mãn quy định _"lặp lại cho tới khi nhập xâu rỗng"_, nhận lời chào và thoát sạch sẽ (exit 0). |
| **3.3. Nhập Ctrl+D (EOF)**     | `[Ctrl+D]`                   | `Goodbye hust`            | Bắt tín hiệu EOF, gửi `bye` và thoát an toàn.                                                     |

---

## d) Thang điểm đánh giá (Tổng điểm: 10.0)

|  STT  | Thành phần kiểm thử                     |   Điểm   | Tiêu chí đánh giá chi tiết                                                                                                                                                                                          |
| :---: | :-------------------------------------- | :------: | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| **1** | **Makefile & Biên dịch**                | **1.5đ** | Makefile biên dịch thành công 2 file `server` và `client` với cờ `-Wall -Wextra` không sinh cảnh báo hay lỗi. Target `make clean` dọn dẹp sạch sẽ.                                                                  |
| **2** | **Xử lý tham số dòng lệnh**             | **1.0đ** | Kiểm tra đúng số lượng tham số, phạm vi cổng `1 - 65535` và địa chỉ IPv4 hợp lệ. Thoát với mã lỗi khác 0 khi tham số sai.                                                                                           |
| **3** | **Kịch bản đăng nhập & Khóa tài khoản** | **2.0đ** | Đăng nhập đúng báo `OK`. Sai mật khẩu báo `Not OK`. Nhập sai liên tiếp 3 lần báo `Account is blocked` và tự động cập nhật `status = 0` vào file `account.txt`. Đăng nhập tài khoản bị khóa báo `Account not ready`. |
| **4** | **Mã hóa SHA-256 & Bắt lỗi**            | **2.0đ** | Sau đăng nhập: Encode chuỗi chữ/số thành mã băm SHA-256 64 ký tự hex chữ thường. Chuỗi có ký tự đặc biệt, dấu cách (`Ab15CD$`) phản hồi `Error`.                                                                    |
| **5** | **Tích hợp kịch bản Client - Server**   | **1.5đ** | Tương tác hoàn chỉnh theo mẫu đề bài: hiển thị `Insert password`, mã hash và kết thúc với `Goodbye <username>`.                                                                                                     |
| **6** | **Thoát ứng dụng với chuỗi rỗng**       | **1.0đ** | Khi người dùng ấn Enter ngay (chuỗi rỗng), Client gửi ngắt phiên, nhận thông báo `Goodbye <username>` và thoát sạch sẽ (returncode = 0).                                                                            |
| **7** | **Phục vụ đồng thời nhiều Client**      | **1.0đ** | Server UDP tiếp nhận và phục vụ nhiều Client đồng thời, duy trì phiên độc lập cho từng Client mà không bị nghẽn, lẫn lộn hoặc xung đột trạng thái.                                                                  |
