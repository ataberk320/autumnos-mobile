SELINUX_DEVEL ?= /usr/share/selinux/devel/Makefile

MODULE := AutumnSysPolicy
POLICY := $(MODULE).te
FILE_CONTEXTS := $(MODULE).fc
PACKAGE := $(MODULE).pp

.PHONY: all clean install

all: $(PACKAGE)

$(PACKAGE): $(POLICY) $(FILE_CONTEXTS)
	$(MAKE) -f $(SELINUX_DEVEL) $(PACKAGE)

install: $(PACKAGE)
	install -D -m 0644 $(PACKAGE) \
		$(DESTDIR)/etc/selinux/AutumnOS/$(PACKAGE)

clean:
	rm -f $(PACKAGE) $(MODULE).mod $(MODULE).mod.c
