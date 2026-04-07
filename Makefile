CC      ?= gcc
CFLAGS  = -Wall -Wextra -Werror -std=c99 -Os -D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE
LDFLAGS = -static -s

SRC_DIR = src
SRCS    = $(SRC_DIR)/json_builder.c \
          $(SRC_DIR)/collector_host.c \
          $(SRC_DIR)/collector_cpu.c \
          $(SRC_DIR)/collector_mem.c \
          $(SRC_DIR)/collector_disk.c \
          $(SRC_DIR)/collector_net.c \
          $(SRC_DIR)/report_builder.c \
          $(SRC_DIR)/config.c \
          $(SRC_DIR)/http_post.c

MAIN    = $(SRC_DIR)/main.c

OBJS    = $(SRCS:.c=.o) $(MAIN:.c=.o)
TARGET  = zdash-agent

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(SRC_DIR)/*.o $(TARGET)
