SHELL := /bin/bash
DEVBOX ?= devbox
PROJECT := $(CURDIR)

.PHONY: help setup fetch rpms iso validate manifest all clean

help:
	@echo "Fedora KWE Remix build targets (all builds run inside the devbox distrobox):"
	@echo "  make setup     # one-time build tooling + COPR repos inside devbox"
	@echo "  make fetch     # fetch/verify Fedora Everything ISO + COPR RPMs into build/cache"
	@echo "  make rpms      # build the four remix RPMs inside devbox"
	@echo "  make iso       # build out/iso/fedora-kwe-remix-45-x86_64.iso inside devbox"
	@echo "  make validate  # validate kickstart, RPMs, ISO contents/md5/boot images"
	@echo "  make manifest  # write manifests/fedora-kwe-remix.lock (needs network)"
	@echo "  make all       # fetch, rpms, iso, validate"

setup:
	distrobox enter $(DEVBOX) -- sudo bash $(PROJECT)/scripts/devbox-setup.sh

fetch:
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/fetch-inputs.sh

rpms:
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/build-rpms.sh
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/build-ogc-rpms.sh

iso:
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/build-iso.sh

validate:
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/validate.sh

manifest:
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/write-manifest.sh

all:
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/fetch-inputs.sh
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/build-iso.sh
	distrobox enter $(DEVBOX) -- bash $(PROJECT)/scripts/validate.sh

clean:
	rm -rf build/rpmbuild build/iso out/iso
