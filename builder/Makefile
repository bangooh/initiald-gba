GO ?= go
DIST := dist
APP := $(DIST)/InitialDRomBuilder.app
BIN := $(APP)/Contents/MacOS/InitialDRomBuilder
ID := $(shell python3 desktop_check.py --source-id)
FLAGS := -trimpath -buildvcs=false
MAC := CGO_ENABLED=1 GOOS=darwin MACOSX_DEPLOYMENT_TARGET=12.0

.PHONY: check windows macos

check:
	$(GO) vet ./...
	$(GO) test -count=1 -v ./...

windows:
	test "$$(printf %s $(ID) | wc -c)" -eq 64
	mkdir -p $(DIST)
	CGO_ENABLED=0 GOOS=windows GOARCH=amd64 $(GO) build $(FLAGS) -ldflags="-s -w -H=windowsgui -X main.sourceID=$(ID)" -o $(DIST)/InitialDRomBuilder.exe .

macos:
	test "$$(uname -s)" = Darwin
	test "$$(printf %s $(ID) | wc -c)" -eq 64
	mkdir -p "$(APP)/Contents/MacOS"
	cp Info.plist "$(APP)/Contents/"
	plutil -lint "$(APP)/Contents/Info.plist"
	$(MAC) GOARCH=arm64 CC="clang -arch arm64" $(GO) build $(FLAGS) -ldflags="-X main.sourceID=$(ID)" -o $(DIST)/arm64 .
	$(MAC) GOARCH=amd64 CC="clang -arch x86_64" $(GO) build $(FLAGS) -ldflags="-X main.sourceID=$(ID)" -o $(DIST)/x86_64 .
	lipo -create $(DIST)/arm64 $(DIST)/x86_64 -output "$(BIN)"
	lipo -verify_arch arm64 x86_64 "$(BIN)"
	codesign --force --sign - --timestamp=none "$(APP)"
	codesign --verify --strict "$(APP)"
	python3 desktop_check.py macos
