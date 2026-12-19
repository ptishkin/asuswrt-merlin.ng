/*
 * dhd_devreset — честный шаг 2 лестницы сброса WiFi (asuswrt-merlin, dhd-pcie).
 *
 * Штатный `wl iovar devreset 1` не работает: wl шлёт WLC_SET_VAR (263), который
 * драйвер пересылает прямо в dongle-прошивку, а iovar `devreset` живёт в
 * bus-таблице dhdpcie_iovars и достаётся только через DHD_SET_VAR
 * (dhd-ioctl, magic 0x00444944) -> dhd_ioctl_process -> dhdpcie_iovars
 * -> dhd_bus_devreset.
 *
 * Семантика dhd_bus_devreset (не-OEM_ANDROID ветка, роутер):
 *   off (flag=TRUE):  dhd_bus_stop -> dhd_flow_rings_deinit ->
 *                     dhdpcie_bus_release_dongle -> dongle_reset=TRUE
 *   on  (flag=FALSE): dhdpcie_dongle_attach -> dhd_bus_download_firmware
 *                     (перезаливка fw!) -> dhd_bus_init -> dongle_reset=FALSE
 * Полный цикл off -> on = power-cycle dongle с перезаливкой прошивки.
 *
 * Внимание: после `off` интерфейс мёртв до `on`; все iovar кроме devreset
 * вернут BCME_NOTREADY. Требуется root (CAP_NET_ADMIN).
 *
 * Сборка: arm-linux-gnueabi-gcc -O2 -o dhd_devreset dhd_devreset.c
 * Использование: dhd_devreset <ifname> get|on|off
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <linux/sockios.h>

#define DHD_IOCTL_MAGIC 0x00444944
#define DHD_SET_VAR     3
#define DHD_GET_VAR     2

typedef struct wl_ioctl {
    unsigned int cmd;
    void *buf;
    unsigned int len;
    unsigned char set;
    unsigned int used;
    unsigned int needed;
    unsigned int driver;   /* 4 байта поверх wl_ioctl_t: драйвер читает как ioc.driver
                              (dhd_linux.c:8422-8427) — сюда кладём magic */
} wl_ioctl_t;

static int dhd_iovar(const char *ifname, const char *name, void *val, int vlen, int set)
{
    struct ifreq ifr;
    wl_ioctl_t ioc;
    char buf[256];
    int s, ret;

    /* буфер: имя iovar + NUL + значение */
    int nlen = strlen(name) + 1;
    if (nlen + (set ? vlen : 0) > (int)sizeof(buf)) {
        fprintf(stderr, "buffer too small\n");
        return -1;
    }
    memcpy(buf, name, nlen);
    if (set && val) memcpy(buf + nlen, val, vlen);

    memset(&ioc, 0, sizeof(ioc));
    ioc.cmd    = set ? DHD_SET_VAR : DHD_GET_VAR;
    ioc.buf    = buf;
    ioc.len    = set ? nlen + vlen : sizeof(buf);
    ioc.set    = set ? 1 : 0;
    ioc.driver = DHD_IOCTL_MAGIC;   /* ключ: локальная обработка в dhd, не в dongle */

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    ifr.ifr_data = (caddr_t)&ioc;

    if ((s = socket(AF_INET, SOCK_DGRAM, 0)) < 0) { perror("socket"); return -1; }
    ret = ioctl(s, SIOCDEVPRIVATE, &ifr);
    close(s);
    if (ret < 0) { perror("ioctl"); return ret; }

    if (!set && val) memcpy(val, buf + nlen, vlen);
    return 0;
}

static void usage(const char *p)
{
    fprintf(stderr,
        "usage: %s <ifname> get|on|off\n"
        "  get  — прочитать текущее состояние devreset (безопасно)\n"
        "  off  — power OFF dongle (flag=TRUE): bus stop, release dongle\n"
        "  on   — power ON + перезаливка прошивки (flag=FALSE)\n"
        "Полный цикл: %s ethX off && %s ethX on\n",
        p, p, p);
}

int main(int argc, char **argv)
{
    if (argc < 3 || strlen(argv[1]) >= IFNAMSIZ) {
        usage(argv[0]);
        return 1;
    }
    const char *ifname = argv[1];

    if (!strcmp(argv[2], "get")) {
        int st = 0;
        if (dhd_iovar(ifname, "devreset", &st, sizeof(st), 0) != 0)
            return 1;
        printf("devreset=%d\n", st);
        return 0;
    }
    if (!strcmp(argv[2], "off") || !strcmp(argv[2], "on")) {
        int v = !strcmp(argv[2], "off") ? 1 : 0;
        /* off: flag=TRUE — power OFF dongle; on: flag=FALSE — power ON + fw */
        printf("%s dongle on %s...\n", v ? "Power OFF" : "Power ON", ifname);
        return dhd_iovar(ifname, "devreset", &v, sizeof(v), 1) == 0 ? 0 : 1;
    }
    usage(argv[0]);
    return 1;
}
