# SPDX-License-Identifier: GPL-2.0-or-later
PYTHON ?= python3
VERSION ?= 4
MESSAGES ?= ja
BUILDER := pc88va/build
PROJECT := $(PYTHON) -B $(BUILDER)/project.py
DISK := msdos4-pc88va-2hd.d88

.PHONY: dev hdd all invalidate-disk emu-source emu dist check clean
all: emu
	$(RM) -r build/dos
	$(PYTHON) -B $(BUILDER)/build.py --messages '$(MESSAGES)' --output build/dos
	$(PROJECT) publish build/dos/$(DISK)

dev hdd: all
	$(PYTHON) -B $(BUILDER)/devmedia.py $@

# Invalidate even if preparing/building emu2 fails. A dist-only run keeps the disk.
ifneq ($(filter all dev hdd,$(or $(MAKECMDGOALS),all)),)
emu-source: | invalidate-disk
endif

invalidate-disk:
	$(RM) out/SHA256SUMS out/$(DISK) out/$(DISK).xz
	$(RM) out/msdos4-va-dev.zip out/msdos4-va-dev-40m.hdi out/msdos4-va-dev-40m.hdi.xz

emu-source:
	$(PROJECT) emu

emu: emu-source
	@command -v '$(firstword $(CC))' >/dev/null || { echo 'emu2 requires a C compiler (CC=$(CC))' >&2; exit 1; }
	@command -v '$(firstword $(MAKE))' >/dev/null || { echo 'emu2 requires GNU make (MAKE=$(MAKE))' >&2; exit 1; }
	$(MAKE) -C build/emu2

dist: emu-source
	$(PROJECT) dist '$(VERSION)'

# A standalone check never builds; combined goals must wait for publication.
ifneq ($(filter all dev hdd,$(MAKECMDGOALS)),)
check: all
endif
check:
	$(PROJECT) check

clean:
	$(RM) -r build out
