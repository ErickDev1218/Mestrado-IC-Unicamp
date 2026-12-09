BUILD_DIR ?= build

.PHONY: all configure clean
all: configure
	cmake --build $(BUILD_DIR) --config Release

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release

clean:
	cmake -E rm -rf $(BUILD_DIR)
