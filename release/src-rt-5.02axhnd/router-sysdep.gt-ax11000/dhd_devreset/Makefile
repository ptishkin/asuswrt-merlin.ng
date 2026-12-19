#
# Router dhd_devreset Makefile
#
# Тулза для честного шага 2 лестницы сброса WiFi: DHD_SET_VAR iovar "devreset"
# с magic 0x00444944 через SIOCDEVPRIVATE (см. plans/monitoring/plans/dhd-devreset-tool-plan.md)
#
# Сборка: make -C dhd_devreset TOP=<router-top> SRCBASE=<wl-srcbase> CC=<cross-gcc> STRIP=<cross-strip>
# Установка: make -C dhd_devreset install INSTALLDIR=<install-dir> ...
#

include $(TOP)/.config

CFLAGS += -I. -I$(TOP)/shared -I$(SRCBASE)/include -I$(SRCBASE)/../components/shared -I$(SRCBASE)/../components/wlioctl/include -I$(SRCBASE)/../components/proto/include -I$(SRCBASE)/common/include

# Тулза не использует nvram/shared/wlcsm — только libc и sys/ioctl.
# Линкуем статически, чтобы не тянуть зависимости.
LDFLAGS += -static

OBJS := dhd_devreset.o

all: dhd_devreset

clean:
	rm -f *.o dhd_devreset .*.depend

install: all
	install -d $(INSTALLDIR)/usr/sbin
	install dhd_devreset $(INSTALLDIR)/usr/sbin
	$(STRIP) $(INSTALLDIR)/usr/sbin/dhd_devreset

dhd_devreset: $(OBJS)
	$(CC) -o $@ $(OBJS) $(LDFLAGS)

%.o: .%.depend
.%.depend: %.c
	$(CC) $(CFLAGS) -M $< > $@

-include $(OBJS:%.o=.%.depend)
