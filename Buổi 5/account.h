/**
 * @file account.h
 * @brief Định nghĩa cấu trúc dữ liệu và các thao tác trên cơ sở dữ liệu account.txt.
 * Học phần: IT4062 - Lập trình mạng
 */

#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_USER_LEN        64
#define MAX_PASS_LEN        64
#define STATUS_BLOCKED      0
#define STATUS_ACTIVE       1
#define MAX_FAILED_ATTEMPTS 3

/**
 * @brief Cấu trúc lưu thông tin của một tài khoản trong danh sách liên kết đơn.
 */
typedef struct Account {
    char username[MAX_USER_LEN];
    char password[MAX_PASS_LEN];
    int  status;                 /* 1: Active, 0: Blocked/Not ready */
    int  failed_attempts;        /* Đếm số lần đăng nhập sai liên tiếp */
    struct Account *next;
} Account;

/**
 * @brief Tải danh sách tài khoản từ file (mỗi dòng: <username> <password> <status>).
 * 
 * @param[in] filepath Đường dẫn tới file account.txt.
 * @return Account* Con trỏ trỏ tới node đầu danh sách liên kết (NULL nếu file rỗng hoặc lỗi).
 */
Account* load_accounts(const char *filepath);

/**
 * @brief Ghi đè toàn bộ danh sách tài khoản hiện tại vào file.
 * 
 * @param[in] filepath Đường dẫn tới file account.txt.
 * @param[in] head Con trỏ trỏ tới node đầu danh sách tài khoản.
 * @return int 1 nếu lưu thành công, 0 nếu mở file thất bại.
 */
int save_accounts(const char *filepath, const Account *head);

/**
 * @brief Tìm kiếm tài khoản theo tên đăng nhập.
 * 
 * @param[in] head Node đầu danh sách tài khoản.
 * @param[in] username Tên đăng nhập cần tìm.
 * @return Account* Con trỏ tới tài khoản tìm thấy, hoặc NULL nếu không tồn tại.
 */
Account* find_account(Account *head, const char *username);

/**
 * @brief Cập nhật trạng thái của tài khoản và lưu lại file ngay lập tức.
 * 
 * @param[in] filepath Đường dẫn file account.txt.
 * @param[in] head Node đầu danh sách tài khoản.
 * @param[in] username Tên đăng nhập cần cập nhật.
 * @param[in] new_status Trạng thái mới (0: blocked, 1: active).
 * @return int 1 nếu cập nhật thành công, 0 nếu không tìm thấy hoặc lỗi ghi file.
 */
int update_account_status(const char *filepath, Account *head, const char *username, int new_status);

/**
 * @brief Giải phóng toàn bộ bộ nhớ đã cấp phát cho danh sách tài khoản.
 * 
 * @param[in] head Node đầu danh sách tài khoản.
 */
void free_accounts(Account *head);

#endif /* ACCOUNT_H */
