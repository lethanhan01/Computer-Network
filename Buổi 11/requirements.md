# BÀI TẬP TUẦN 11 - IT4062

**Hạn nộp:** cuối buổi học hiện tại, điểm cộng cho các sinh viên nộp bài đúng và sớm nhất.

**Yêu cầu nộp bài:**

- Tạo `Makefile` để biên dịch.
- Đóng gói tất cả file mã nguồn, `Makefile` vào một file nén có tên theo định dạng `HotenSV_MSSV_HW11.zip`. Ví dụ: `NguyenVanA_20161234_HW11.zip`.
- Nộp bài theo quy định.

**Đề bài:** Tạo một ứng dụng với các yêu cầu sau:

Ứng dụng hỗ trợ login/logout và gửi file cho người dùng sử dụng `select()` kết hợp non-blocking.

> [!NOTE]
> **Lưu ý đối chiếu với bộ tự chấm ([HUONG_DAN_TU_CHAM.md](HUONG_DAN_TU_CHAM.md) & [grade.py](grade.py)):**
> Tài liệu dưới đây giữ nguyên toàn bộ nội dung gốc từ `LTM_HW11_20261.docx`. Phần mô tả trên vẫn giữ cụm `login/logout` kế thừa từ đề cũ, nhưng giao thức (Mục 3) và bộ tự chấm thực tế chỉ kiểm thử hai chức năng gửi xâu (`STR`) và gửi tệp (`FILE`), kèm các cổng kiểm tra bắt buộc (`G1`/`G2`/`G3`) cho `select()` và chế độ non-blocking.

- Phát triển tiếp từ bài **HW9**.

> [!CAUTION]
> Nếu server không dùng `select()`, có socket không ở chế độ non-blocking, hoặc dùng `fork`/`thread`/`poll`/`epoll` thì **không có điểm**.

---

## 1. Sơ đồ

```text
socket → ioctl(FIONBIO) → bind → listen → FD_ZERO → FD_SET → select ◄───────────┐
   select hết giờ        → close mọi socket → kết thúc                           │
   socket lắng nghe      → accept → FD_SET ──────────────────────────────────────┤
   kết nối có dữ liệu    → recv ─ eof  → close → FD_CLR ─────────────────────────┤
                                └ data → xử lý → send ───────────────────────────┘
```

```mermaid
flowchart TD
    A["socket"] --> B["ioctl(FIONBIO)"]
    B --> C["bind → listen"]
    C --> D["FD_ZERO → FD_SET"]
    D --> E{"select"}
    E -->|"select hết giờ"| F["close mọi socket"]
    F --> G(["kết thúc"])
    E -->|"socket lắng nghe"| H["accept"]
    H --> I["FD_SET"]
    I --> E
    E -->|"kết nối có dữ liệu"| J{"recv"}
    J -->|"eof"| K["close → FD_CLR"]
    K --> E
    J -->|"data"| L["xử lý → send"]
    L --> E
```

---

## 2. Phía Server

Khởi chạy server theo cú pháp:

```bash
./server PortNumber [IdleSec]
# Ví dụ:
./server 5500 30
```

- `IdleSec` từ `1` đến `3600`, mặc định `180`. Tham số sai: thoát mã khác `0`.
- Một tiến trình, một luồng. Khi rảnh không tốn CPU.

| Tình huống                                | Hành vi bắt buộc                                                                     |
| :---------------------------------------- | :----------------------------------------------------------------------------------- |
| Nhiều kết nối đang chờ                    | `accept` đến khi `EWOULDBLOCK` trong một lượt; socket mới phải đặt non-blocking      |
| Có dữ liệu                                | `recv` đến khi `EWOULDBLOCK`, rồi mới quay lại `select`                              |
| Client gửi dở rồi im                      | Không chặn client khác; gửi tiếp vẫn đúng                                            |
| `send` gửi thiếu hoặc `EWOULDBLOCK`       | Giữ phần còn lại, đợi `select` báo ghi được rồi gửi tiếp. Không gọi `send` quay vòng |
| Client đóng hoặc ngắt đột ngột            | `close` + `FD_CLR`, in `[IP:port] Client disconnected.`, server vẫn sống             |
| Không có sự kiện nào trong `IdleSec` giây | Đóng từng client và socket lắng nghe, in `Server idle timeout.`, thoát mã `0`        |
| Vẫn có hoạt động                          | Không được hết giờ (đồng hồ tính lại sau mỗi sự kiện)                                |

---

## 3. Giao thức (giữ nguyên HW9)

| Chiều | Header                  | Theo sau      |
| :---: | :---------------------- | :------------ |
| C → S | `STR <len>\n`           | `<len>` byte  |
| C → S | `FILE <size> <tên>\n`   | `<size>` byte |
| S → C | `<letters>\n<digits>\n` | kết quả xâu   |
| S → C | `<MD5 in hoa>\n`        | kết quả file  |
| S → C | `Error: <thông báo>\n`  | lỗi           |

---

## 4. Việc cần làm trên mã HW9

| Ô trong sơ đồ      | HW9                              | HW11 phải có                                                                             |
| :----------------- | :------------------------------- | :--------------------------------------------------------------------------------------- |
| `ioctl`            | Non-blocking                     | `ioctl(FIONBIO)` cho socket lắng nghe trước `bind`, và cho mọi socket do `accept` trả về |
| `accept`, `FD_SET` | `select` báo có kết nối          | Nhận hết kết nối đang chờ, đến `EWOULDBLOCK`                                             |
| `recv`             | Đọc một lần mỗi lượt là đủ       | Đọc đến `EWOULDBLOCK` mỗi lượt                                                           |
| `send`             | Không để client chậm chặn server | Gửi thiếu hoặc `EWOULDBLOCK`: chờ `select` báo ghi được                                  |
| `close`, `FD_CLR`  | Dọn client                       | Như HW9, gồm cả khi hết giờ                                                              |
| `select` timeout   | Chờ vô hạn                       | Chờ `IdleSec` giây; hết giờ thì đóng mọi socket, kết thúc                                |

---

## 5. Phía Client

- Dùng lại client HW9. Mở từ 3–5 client để thử:

```bash
./client IPAddress PortNumber
```

---

## 6. Thang điểm tự động (10 điểm)

|    Mã    |      Điểm | Kiểm tra                                                                        |
| :------: | --------: | :------------------------------------------------------------------------------ |
|   `C1`   |    `0.50` | `make` tạo `server`, `client`                                                   |
|   `C2`   |    `0.50` | Tham số sai → mã ≠ `0`                                                          |
|   `M1`   |    `1.00` | Gửi xâu hợp lệ và không hợp lệ qua `./client`                                   |
|   `M2`   |    `1.00` | Gửi file văn bản 1 MB, lưu đúng, MD5 đúng                                       |
|   `N1`   |    `1.50` | 20 kết nối chờ sẵn: `accept` hết trong một lượt, đến `EWOULDBLOCK`              |
|   `N2`   |    `1.00` | `recv` đến `EWOULDBLOCK`; hai yêu cầu dính nhau                                 |
|   `N3`   |    `1.00` | Dữ liệu rời rạc, từng byte; lệnh lạ → `Error` rồi đóng                          |
|   `N4`   |    `1.00` | Client không đọc phản hồi; `send` gửi thiếu / `EWOULDBLOCK` (bộ chấm ép xảy ra) |
|   `N5`   |    `1.50` | Timeout: đúng hạn, đóng hết, mã `0`; có hoạt động thì không hết giờ             |
|   `N6`   |    `1.00` | 150 kết nối, ngắt đột ngột, không rò rỉ socket, rảnh không tốn CPU              |
| **Tổng** | **10.00** | 10 kiểm thử tự động (chưa tính điều kiện cổng bắt buộc)                         |

---

> [!IMPORTANT]
> **Lưu ý:** tên file thực thi sau khi biên dịch là `server` và `client`.
