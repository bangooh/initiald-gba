GO ?= go
DIST := dist
APP := $(DIST)/InitialDRomBuilder.app
BIN := $(APP)/Contents/MacOS/InitialDRomBuilder
FLAGS := -trimpath -buildvcs=false
MAC := CGO_ENABLED=1 GOOS=darwin MACOSX_DEPLOYMENT_TARGET=12.0

.PHONY: check windows macos

check:
	$(GO) vet ./...
	$(GO) test -count=1 -v ./...

windows:
	mkdir -p $(DIST)
	CGO_ENABLED=0 GOOS=windows GOARCH=amd64 $(GO) build $(FLAGS) -ldflags="-s -w -H=windowsgui" -o $(DIST)/InitialDRomBuilder.exe .

macos:
	test "$$(uname -s)" = Darwin
	mkdir -p "$(APP)/Contents/MacOS"
	cp Info.plist "$(APP)/Contents/"
	plutil -lint "$(APP)/Contents/Info.plist"
	$(MAC) GOARCH=arm64 CC="clang -arch arm64" $(GO) build $(FLAGS) -o $(DIST)/arm64 .
	$(MAC) GOARCH=amd64 CC="clang -arch x86_64" $(GO) build $(FLAGS) -o $(DIST)/x86_64 .
	lipo -create $(DIST)/arm64 $(DIST)/x86_64 -output "$(BIN)"
	lipo -verify_arch arm64 x86_64 "$(BIN)"
	codesign --force --sign - --timestamp=none "$(APP)"
	codesign --verify --strict "$(APP)"
