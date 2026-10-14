CC = gcc
CFLAGS = -Wall -Wextra -O2

# Thong tin sinh vien de dong goi nop bai
NAME = LeThanhAn
MSSV = 20235631
ZIP_NAME = $(NAME)_$(MSSV)_HW6.zip

COMMON_OBJS = protocol.o
SERVER_OBJS = server.o $(COMMON_OBJS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

all: server client

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o server $(SERVER_OBJS)

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o client $(CLIENT_OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf server client *.o *.zip received_files

zip: clean
	zip -r $(ZIP_NAME) Makefile *.c *.h

submit: zip

test: all
	./grade_hw6 ./server ./client

.PHONY: all clean zip submit test
