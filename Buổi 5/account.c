/**
 * @file account.c
 * @brief Hiện thực các thao tác đọc, ghi, tìm kiếm và cập nhật tài khoản trên file account.txt.
 * Học phần: IT4062 - Lập trình mạng
 */

#include "account.h"

Account* load_accounts(const char *filepath) {
    FILE *file = fopen(filepath, "r");
    if (!file) {
        return NULL;
    }

    Account *head = NULL;
    Account *tail = NULL;
    char user[MAX_USER_LEN];
    char pass[MAX_PASS_LEN];
    int status = 0;

    while (fscanf(file, "%63s %63s %d", user, pass, &status) == 3) {
        Account *node = (Account *)malloc(sizeof(Account));
        if (!node) {
            break;
        }
        snprintf(node->username, sizeof(node->username), "%s", user);
        snprintf(node->password, sizeof(node->password), "%s", pass);
        node->status = status;
        node->failed_attempts = 0;
        node->next = NULL;

        if (!head) {
            head = node;
            tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
    }

    fclose(file);
    return head;
}

int save_accounts(const char *filepath, const Account *head) {
    FILE *file = fopen(filepath, "w");
    if (!file) {
        return 0;
    }

    const Account *curr = head;
    while (curr) {
        fprintf(file, "%s %s %d\n", curr->username, curr->password, curr->status);
        curr = curr->next;
    }

    fclose(file);
    return 1;
}

Account* find_account(Account *head, const char *username) {
    if (!head || !username) {
        return NULL;
    }
    Account *curr = head;
    while (curr) {
        if (strcmp(curr->username, username) == 0) {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

int update_account_status(const char *filepath, Account *head, const char *username, int new_status) {
    Account *acc = find_account(head, username);
    if (!acc) {
        return 0;
    }
    acc->status = new_status;
    return save_accounts(filepath, head);
}

void free_accounts(Account *head) {
    Account *curr = head;
    while (curr) {
        Account *temp = curr->next;
        free(curr);
        curr = temp;
    }
}
