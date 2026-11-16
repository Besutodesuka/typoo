APP := build/Typoo.app
DEST := $(HOME)/Applications/Typoo.app
AGENT := $(HOME)/Library/LaunchAgents/app.typoo.Typoo.plist
LSREGISTER := /System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister

.PHONY: build test install uninstall

build:
	mkdir -p $(APP)/Contents/MacOS
	cp Info.plist $(APP)/Contents/
	swiftc -O -swift-version 5 Typoo.swift -o $(APP)/Contents/MacOS/Typoo
	codesign --force --sign - $(APP)

test: build
	./test.sh $(APP)/Contents/MacOS/Typoo

install: build
	-pkill -x Typoo
	rm -rf $(DEST)
	mkdir -p $(HOME)/Applications
	cp -R $(APP) $(DEST)
	$(LSREGISTER) -f $(DEST)
	/System/Library/CoreServices/pbs -update
	mkdir -p $(dir $(AGENT))
	cp app.typoo.Typoo.plist $(AGENT)
	open $(DEST)

uninstall:
	-pkill -x Typoo
	rm -rf $(DEST) $(AGENT)
	/System/Library/CoreServices/pbs -update
