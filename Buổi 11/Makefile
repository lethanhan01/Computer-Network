CC       = gcc
CFLAGS   = -Wall -Wextra -O2
ZIP_NAME = LeThanhAn_20235631_HW11.zip

all: server client

server: server.c protocol.c protocol.h
	$(CC) $(CFLAGS) -o $@ server.c protocol.c

client: client.c protocol.c protocol.h
	$(CC) $(CFLAGS) -o $@ client.c protocol.c

clean:
	rm -rf server client received_files

zip: clean
	rm -f $(ZIP_NAME)
	python3 -c "import zipfile; z = zipfile.ZipFile('$(ZIP_NAME)', 'w', zipfile.ZIP_DEFLATED); [z.write(f) for f in ('Makefile', 'protocol.h', 'protocol.c', 'server.c', 'client.c')]; z.close()"

.PHONY: all clean zip
