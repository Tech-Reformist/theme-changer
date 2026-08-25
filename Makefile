APP     := myspin-themes
CC      ?= cc
PKGDEPS := gtk+-3.0 xapp

ifeq ($(shell pkg-config --exists $(PKGDEPS); echo $$?),1)
$(error pkg-config can't find one of: $(PKGDEPS). Install libgtk-3-dev and libxapp-dev.)
endif

CFLAGS  ?= -O2 -g
CFLAGS  += -Wall -Wextra $(shell pkg-config --cflags $(PKGDEPS))
LDLIBS  += $(shell pkg-config --libs $(PKGDEPS))

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:.c=.o)
HDRS := $(wildcard src/*.h)

.PHONY: all run install-user clean

all: $(APP)

$(APP): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

run: $(APP)
	./$(APP)

# Copies sample packs into the per-user dir the app already scans (no root).
install-user:
	mkdir -p $(HOME)/.config/myspin-themes/packs
	cp -v packs/*.conf $(HOME)/.config/myspin-themes/packs/

clean:
	rm -f $(OBJS) $(APP)
