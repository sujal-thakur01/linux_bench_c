CC = gcc
CFLAGS = -O2 -Wall -Wextra -pthread
TARGET = build/bench
SRCS = src/main.c src/bench.c src/test_call.c
OBJS = build/main.o build/bench.o build/test_call.o

.PHONY: all run clean docker

all: $(TARGET)

$(TARGET): $(OBJS)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

build/%.o: src/%.c src/bench.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf build

docker:
	@mkdir -p results
	docker build -t linux_bench_c .
	docker run --rm -v "$(PWD)/results:/app/results" linux_bench_c
