CC       = gcc
CFLAGS   = -Wall -Wextra -O2

NAME     = LeThanhAn
MSSV     = 20235631
ZIP_NAME = $(NAME)_$(MSSV)_HW10.zip

COMMON_OBJS = protocol.o
SERVER_OBJS = server.o $(COMMON_OBJS)
CLIENT_OBJS = client.o $(COMMON_OBJS)

all: server client

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o server $(SERVER_OBJS)

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o client $(CLIENT_OBJS)

%.o: %.c protocol.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf server client *.o received_files

zip: clean
	rm -f $(ZIP_NAME)
	python3 -c "import zipfile; z = zipfile.ZipFile('$(ZIP_NAME)', 'w', zipfile.ZIP_DEFLATED); [z.write(f) for f in ('Makefile', 'protocol.h', 'protocol.c', 'server.c', 'client.c')]; z.close()"

submit: zip

test: all
	python3 grade.py --dir .

.PHONY: all clean zip submit test
