CC = cc
CFLAGS = -O2 -Wall -Wextra -I.
FEATURES = -DFEATURE_AUTOTILING=1 -DFEATURE_SWAP=1
SRCS = main.c src/i3-ipc.c src/i3-json.c src/i3-tree.c src/feats/autotiling.c src/feats/swap.c
PREFIX ?= /usr
BINDIR = $(PREFIX)/bin

i3-qol: $(SRCS)
	mkdir -p target
	$(CC) $(CFLAGS) $(FEATURES) -o target/$@ $(SRCS)

install: i3-qol
	install -Dm755 target/i3-qol $(DESTDIR)$(BINDIR)/i3-qol

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/i3-qol

clean:
	rm -f target/i3-qol

.PHONY: install uninstall clean
