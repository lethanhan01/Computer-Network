CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -pthread
LDLIBS  = -lcrypto -pthread

NAME     = LeThanhAn
MSSV     = 20235631
ZIP_NAME = $(NAME)_$(MSSV)_HW8.zip

COMMON_SRC = common.h crypto.c net.c

all: server client

server: server.c $(COMMON_SRC)
	$(CC) $(CFLAGS) -o server server.c crypto.c net.c $(LDLIBS)

client: client.c $(COMMON_SRC)
	$(CC) $(CFLAGS) -o client client.c crypto.c net.c $(LDLIBS)

clean:
	rm -rf server client *.o account.txt downloads

zip: clean
	rm -f $(ZIP_NAME)
	python3 -c "import zipfile; z = zipfile.ZipFile('$(ZIP_NAME)', 'w', zipfile.ZIP_DEFLATED); [z.write(f) for f in ('Makefile', 'common.h', 'crypto.c', 'net.c', 'server.c', 'client.c')]; z.close()"

submit: zip

.PHONY: all clean zip submit
