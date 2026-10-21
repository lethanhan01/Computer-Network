CC = gcc
CFLAGS = -Wall -Wextra -Werror -O2 -D_FILE_OFFSET_BITS=64
LIBS = -lcrypto

NAME = LeThanhAn
MSSV = 20235631
ZIP_NAME = $(NAME)_$(MSSV)_HW7.zip

COMMON_OBJS = net.o util.o
SERVER_OBJS = server.o $(COMMON_OBJS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

all: server client

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o server $(SERVER_OBJS) $(LIBS)

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o client $(CLIENT_OBJS) $(LIBS)

%.o: %.c proto.h
	$(CC) $(CFLAGS) -c $< -o $@

asan: CFLAGS += -fsanitize=address,undefined -g
asan: clean all

clean:
	rm -rf server client *.o *.zip received_files

zip: clean
	zip -r $(ZIP_NAME) Makefile *.c *.h gen_files.sh

submit: zip

.PHONY: all clean zip submit asan
