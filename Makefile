.PHONY: build build-arm64 demo test test-cpp test-asan test-diff test-e2e test-ask test-standalone captures timing bench clean

CMAKE_GEN := $(shell command -v ninja >/dev/null 2>&1 && echo "-G Ninja" || echo "")

build:
	cmake -S . -B build $(CMAKE_GEN) -DCMAKE_BUILD_TYPE=Release
	cmake --build build
	./whiteboard --help >/dev/null
	./draw --help >/dev/null
	@test -s web/app.js && test -s web/ink.js && test -s web/app.css && test -s web/index.html
	@echo "Doodle 0.2.0 (C++20) ready"

build-arm64:
	cmake -S . -B build-arm64 $(CMAKE_GEN) -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64.cmake \
		-DDOODLE_BUILD_TESTS=OFF -DDOODLE_BUILD_QT_UI=OFF
	cmake --build build-arm64

test-cpp: build
	ctest --test-dir build --output-on-failure

test-asan:
	cmake -S . -B build-asan $(CMAKE_GEN) -DCMAKE_BUILD_TYPE=Debug -DDOODLE_ENABLE_SANITIZERS=ON
	cmake --build build-asan
	ctest --test-dir build-asan --output-on-failure

test-diff: build
	python3 tests/differential.py build

test-e2e: build
	node tests/browser_e2e.mjs build/doodle-host

bench: build
	python3 bench/benchmark.py --label cpp20-v0.3.0 --out bench/results-cpp.json -- ./build/doodle-host

demo: build
	./whiteboard --open

test: build
	python3 tests/verify.py

captures: build
	python3 tests/demo.py

timing: build
	python3 tests/latency.py

test-ask: build
	python3 tests/ask.py

test-standalone: build
	./setup-voice --check
	python3 tests/standalone.py

clean:
	rm -rf build build-asan build-arm64
