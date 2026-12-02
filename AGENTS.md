# AGENTS.md — IT4062 Lập Trình Mạng

## Quy chuẩn mã nguồn bắt buộc

- **Mã nguồn C (`.c`, `.h`):** tuân thủ toàn bộ 5 nhóm quy chuẩn tại [.agents/rules/c-best-practices.md](.agents/rules/c-best-practices.md) (tự động kích hoạt khi tạo/sửa file C).
- **Tài liệu quy chuẩn đầy đủ (gồm `Makefile` và ví dụ chi tiết):** tham khảo [CONVENTIONS.md](CONVENTIONS.md).

## Tiêu chí hoàn thành trước khi bàn giao

1. Biên dịch sạch với `make` (`-Wall -Wextra`, không sinh cảnh báo mới) trên Linux/WSL.
2. Mã C đạt đầy đủ quy chuẩn tại [.agents/rules/c-best-practices.md](.agents/rules/c-best-practices.md) (luồng điều khiển đơn giản dùng `switch`/bảng tra cứu/early-return, cú pháp tường minh, an toàn bộ nhớ và mạng, comment 1 dòng giải thích WHY đúng chuẩn).
3. Nếu thư mục bài tập có bộ tự chấm (`grade.py` / `grade_*.sh`), chạy kiểm chứng và xác nhận đạt toàn bộ test liên quan trước khi kết thúc (và đóng gói lại file `.zip` khi người dùng yêu cầu nộp bài).
