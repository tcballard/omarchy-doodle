.PHONY: build demo test captures timing
build:
	python3 -S -m compileall -q sketch.py whiteboard draw tablet vendor/websockets
	python3 -S whiteboard --help >/dev/null
	python3 -S tablet --help >/dev/null
	python3 -S draw --help >/dev/null
	@test -s web/app.js && test -s web/ink.js && test -s web/app.css && test -s web/index.html
	@echo "Whiteboard 0.0.1 ready"
demo: build
	./whiteboard --open
test: build
	python3 tests/verify.py
captures: build
	python3 tests/demo.py
timing: build
	python3 tests/latency.py

.PHONY: test-ask
test-ask: build
	python3 tests/ask.py
