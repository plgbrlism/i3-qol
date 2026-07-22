CC = cc
CFLAGS = -O2 -Wall -Wextra -I.
FEATURES = -DFEATURE_AUTOTILING=1 -DFEATURE_SWAP=1 -DFEATURE_RESIZE=1
SRCS = main.c src/i3-ipc.c src/i3-json.c src/i3-tree.c src/feats/autotiling.c src/feats/swap.c src/feats/resize.c

i3-qol: $(SRCS)
	mkdir -p target
	$(CC) $(CFLAGS) $(FEATURES) -o target/$@ $(SRCS)

clean:
	rm -f target/i3-qol

.PHONY: clean
