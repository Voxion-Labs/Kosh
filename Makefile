CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g -pthread
INCLUDES = -I./include
SRC_DIR = src
OBJ_DIR = obj
TEST_DIR = tests

SRCS = $(filter-out $(SRC_DIR)/main.c, $(wildcard $(SRC_DIR)/*.c))
MAIN_SRC = $(SRC_DIR)/main.c
OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))
MAIN_OBJ = $(OBJ_DIR)/main.o

TEST_SRCS = $(wildcard $(TEST_DIR)/*.c)
TEST_BINS = $(patsubst $(TEST_DIR)/%.c, $(TEST_DIR)/%, $(TEST_SRCS))

TARGET = kosh

# Emscripten WASM Toolchain & Passive Library Sources
EMCC = emcc
EMCC_FLAGS = -I./include -s WASM=1 -s MINIMAL_RUNTIME=1 -s EXPORT_KEEPALIVE=1 -s ALLOW_MEMORY_GROWTH=1 -s EXPORTED_RUNTIME_METHODS='["ccall", "cwrap", "UTF8ToString", "HEAPU8"]' -s EXPORTED_FUNCTIONS='["_malloc", "_free", "_kosh_alloc", "_kosh_free", "_filter_logs", "_extract_page_data", "_extract_tables_csv", "_format_csv_table", "_process_chunk", "_stream_reset", "_stream_get_total_bytes", "_stream_get_chunks_count", "_stream_get_checksum", "_stream_get_line_count", "_scan_secrets", "_scan_deep_bundle", "_shell_eval", "_xray_inspect", "_xray_magic", "_xray_hexdump", "_xray_strings", "_xray_entropy_map", "_ingest_reset", "_ingest_chunk", "_ingest_get_rows_count", "_ingest_get_format"]' -s NO_EXIT_RUNTIME=1 -Oz
WASM_SRCS = $(SRC_DIR)/crypto.c $(SRC_DIR)/filter.c $(SRC_DIR)/validator.c $(SRC_DIR)/utils.c $(SRC_DIR)/shell_eval.c $(SRC_DIR)/html_parser.c $(SRC_DIR)/ingest.c $(SRC_DIR)/stream.c $(SRC_DIR)/scanner.c $(SRC_DIR)/xray.c

.PHONY: all clean run test build-wasm build-tmpl

all: $(TARGET)

build-tmpl:
	go run build.go

$(TARGET): $(OBJS) $(MAIN_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ -lm

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

build-wasm:
	@mkdir -p public
	$(EMCC) $(EMCC_FLAGS) $(WASM_SRCS) -o public/kosh.js

run: build-wasm
	go run main.go

test: $(TEST_BINS)
	@for t in $(TEST_BINS); do echo "Running $$t..."; ./$$t || exit 1; done
	@echo "All tests passed!"

$(TEST_DIR)/%: $(TEST_DIR)/%.c $(OBJS)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^ -lm

clean:
	rm -rf $(OBJ_DIR) $(TARGET) kosh.log $(TEST_BINS) public/kosh.js public/kosh.wasm
