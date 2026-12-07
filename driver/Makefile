obj-m += tps544e27.o

KREL := $(shell uname -r)
KDIR ?= $(or $(wildcard /lib/modules/$(KREL)/build),/usr/src/linux-headers-$(KREL))

.PHONY: all clean

all:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
