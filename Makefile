BUILD_TARGETS :=
BUILD_TARGETS += madvise_file
BUILD_TARGETS += madvise_pid

CFLAGS := -O2 -Wall

all: $(BUILD_TARGETS)

.PHONY: clean
clean:
	rm -f $(BUILD_TARGETS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $<
