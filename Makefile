.PHONY: all wasm test standalone clean

all: wasm

wasm:
	@chmod +x build.sh
	@./build.sh

test:
	@mkdir -p dist
	@clang++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter \
		src/world_gen.cpp src/mesh_gen.cpp src/renderer.cpp src/game.cpp src/exports.cpp src/tests/test_native.cpp \
		-lm -o dist/test_native
	@./dist/test_native

standalone: wasm
	@python3 tools/make_standalone.py

clean:
	@rm -rf dist
