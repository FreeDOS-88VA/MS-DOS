# SPDX-License-Identifier: GPL-2.0-or-later
PYTHON ?= python3
VERSION ?= 4
MESSAGES ?= ja
BUILDER := pc88va/build
PROJECT := $(PYTHON) -B $(BUILDER)/project.py
DISK := msdos4-pc88va-2hd.d88

.PHONY: all emu-source emu dist check clean
all: emu
	$(RM) -r build/dos
	$(PYTHON) -B $(BUILDER)/build.py --messages '$(MESSAGES)' --output build/dos
	$(PROJECT) publish build/dos/$(DISK)

emu-source:
	$(PROJECT) emu

emu: emu-source
	$(MAKE) -C build/emu2

dist: emu-source
	$(PROJECT) dist '$(VERSION)'

check:
	$(PROJECT) check

clean:
	$(RM) -r build out
