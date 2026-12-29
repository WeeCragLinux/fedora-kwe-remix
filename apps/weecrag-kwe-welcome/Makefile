NAME := weecrag-kwe-welcome
VERSION := $(shell sed -n 's/^Version:[[:space:]]*//p' packaging/$(NAME).spec | head -1)
TOP := /tmp/opencode/$(NAME)-rpmbuild
SOURCES := $(TOP)/SOURCES
SPECS := $(TOP)/SPECS
RESULT := $(CURDIR)/result

.PHONY: all archive srpm rpm clean test

all: rpm

archive:
	mkdir -p $(SOURCES) $(SPECS) $(RESULT)
	tar --sort=name --mtime='UTC 2026-01-01' --owner=0 --group=0 --numeric-owner \
		--exclude='./build' --exclude='./result' --exclude='./.git' \
		--exclude='./.copr' --exclude='*.rpm' --exclude='*.src.rpm' \
		--transform='s|^\.|$(NAME)-$(VERSION)|' \
		-czf $(SOURCES)/$(NAME)-$(VERSION).tar.gz .
	cp packaging/$(NAME).spec $(SPECS)/$(NAME).spec

srpm: archive
	rpmbuild -bs $(SPECS)/$(NAME).spec --define "_topdir $(TOP)"
	cp $(TOP)/SRPMS/$(NAME)-$(VERSION)-*.src.rpm $(RESULT)/

rpm: srpm
	rpmbuild -bb $(SPECS)/$(NAME).spec --define "_topdir $(TOP)"
	cp $(TOP)/RPMS/*/$(NAME)-$(VERSION)-*.rpm $(RESULT)/
	cp $(SOURCES)/$(NAME)-$(VERSION).tar.gz $(RESULT)/

test:
	cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
	cmake --build build -j"$$(nproc)"
	ctest --test-dir build --output-on-failure

clean:
	rm -rf $(TOP) $(RESULT) build
