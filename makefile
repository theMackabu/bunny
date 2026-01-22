.PHONY: setup build bunny

setup:
	CC=/opt/homebrew/opt/llvm/bin/clang meson setup build --wipe

build:
	meson compile -C build

bunny: build
	./build/bunny -d examples/hello.bun