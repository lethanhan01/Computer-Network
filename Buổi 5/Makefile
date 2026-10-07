CC = gcc
CFLAGS = -Wall -Wextra -O2

# Thông tin sinh viên để đóng gói nộp bài
# Có thể ghi đè qua lệnh: make zip NAME=HoVaTen MSSV=MaSoSinhVien
NAME = LeThanhAn
MSSV = 20235631
ZIP_NAME = $(NAME)_$(MSSV)_HW5.zip

COMMON_OBJS = protocol.o
SERVER_OBJS = server.o account.o sha256.o $(COMMON_OBJS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

all: server client

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o server $(SERVER_OBJS)

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o client $(CLIENT_OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f server client *.o *.zip

zip: clean
	zip -r $(ZIP_NAME) Makefile *.c *.h account.txt

.PHONY: all clean zip
