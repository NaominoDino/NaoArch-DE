.PHONY: all build clean rebuild

BUILD_DIR := build
GENERATOR := Ninja

all: build

build:
	cmake -B $(BUILD_DIR) -G $(GENERATOR)
	cmake --build $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)

rebuild: clean build