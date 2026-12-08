/*
 * zsi-server: tiny TCP bridge for SLIC bring-up on the Archer C5v (EN751221).
 * Lets a host-side emulator of the stock VP-API drive the real Le9642 over ZSI.
 *
 * Protocol (one text line per request, one reply line):
 *   R <addr>                    -> <val>          32-bit MMIO read  (phys addr)
 *   W <addr> <val>              -> ok             32-bit MMIO write
 *   ZW <if> <cmd> <n> <b..>     -> ok             stock ZSI_bytes_write
 *   ZR <if> <cmd> <n>           -> <b0> <b1> ..   stock ZSI_bytes_read
 *   S <usec>                    -> ok             sleep
 * Only 0x1F000000-0x1FFFFFFF is accessible. Runs over stdin/stdout (via ssh);
 * it opens no network port.
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define REG_BASE 0x1F000000u
#define REG_SIZE 0x01000000u
#define ZSI_BASE 0x1FBD1000u

static volatile uint32_t *regs;

static uint32_t rd(uint32_t a) { return regs[(a - REG_BASE) >> 2]; }
static void wr(uint32_t a, uint32_t v) { regs[(a - REG_BASE) >> 2] = v; }
static int ok_addr(uint32_t a) { return a >= REG_BASE && a < REG_BASE + REG_SIZE && !(a & 3); }

static void udelay(unsigned us)
{
	struct timespec ts = { us / 1000000, (us % 1000000) * 1000 };
	nanosleep(&ts, NULL);
}

static int wait_bit(uint32_t ctl, uint32_t bit)
{
	for (int n = 0; n < 100000; n++) {
		uint32_t v = rd(ctl);
		if (v & bit) {
			wr(ctl, rd(ctl) | bit);
			return 0;
		}
		udelay(2);
	}
	return -1;
}

static uint32_t zbase(int ifc) { return ZSI_BASE + ((uint32_t)ifc << 13); }

static void zcfg(int ifc)
{
	uint32_t b = zbase(ifc);
	wr(b, (rd(b) & 0xE0FFFFEFu) | 0x0F000010u);
}

static int ztx(int ifc, uint8_t byte)
{
	uint32_t b = zbase(ifc);
	wr(b + 4, byte);
	return wait_bit(b + 8, 2);
}

static int zrx(int ifc, uint8_t *byte)
{
	uint32_t b = zbase(ifc);
	wr(b + 8, rd(b + 8) | 1);
	if (wait_bit(b + 8, 4))
		return -1;
	*byte = rd(b + 0xC) & 0xff;
	return 0;
}

static void serve(int ifd, int ofd)
{
	FILE *in = fdopen(ifd, "r"), *out = fdopen(ofd, "w");
	char line[4096];

	while (fgets(line, sizeof(line), in)) {
		char *tok[600];
		int nt = 0;
		for (char *p = strtok(line, " \r\n"); p && nt < 600; p = strtok(NULL, " \r\n"))
			tok[nt++] = p;
		if (!nt)
			continue;
		if (!strcmp(tok[0], "R") && nt == 2) {
			uint32_t a = strtoul(tok[1], NULL, 0);
			if (ok_addr(a)) fprintf(out, "0x%08x\n", rd(a));
			else fprintf(out, "err addr\n");
		} else if (!strcmp(tok[0], "W") && nt == 3) {
			uint32_t a = strtoul(tok[1], NULL, 0);
			if (ok_addr(a)) { wr(a, strtoul(tok[2], NULL, 0)); fprintf(out, "ok\n"); }
			else fprintf(out, "err addr\n");
		} else if (!strcmp(tok[0], "ZW") && nt >= 4) {
			int ifc = atoi(tok[1]), n = atoi(tok[3]), err = 0;
			if (ifc < 0 || ifc > 1 || n != nt - 4) { fprintf(out, "err args\n"); goto flush; }
			zcfg(ifc);
			err |= ztx(ifc, strtoul(tok[2], NULL, 0));
			udelay(10);
			for (int i = 0; i < n; i++) {
				err |= ztx(ifc, strtoul(tok[4 + i], NULL, 0));
				udelay(10);
			}
			fprintf(out, err ? "err timeout\n" : "ok\n");
		} else if (!strcmp(tok[0], "ZR") && nt == 4) {
			int ifc = atoi(tok[1]), n = atoi(tok[3]), err = 0;
			uint8_t b[256];
			if (ifc < 0 || ifc > 1 || n < 0 || n > 256) { fprintf(out, "err args\n"); goto flush; }
			zcfg(ifc);
			err |= ztx(ifc, strtoul(tok[2], NULL, 0));
			udelay(10);
			err |= ztx(ifc, 0x06);
			udelay(10);
			for (int i = 0; i < n && !err; i++) {
				err |= zrx(ifc, &b[i]);
				udelay(10);
			}
			if (err) { fprintf(out, "err timeout\n"); goto flush; }
			for (int i = 0; i < n; i++)
				fprintf(out, i ? " %02x" : "%02x", b[i]);
			fprintf(out, "\n");
		} else if (!strcmp(tok[0], "S") && nt == 2) {
			udelay(strtoul(tok[1], NULL, 0));
			fprintf(out, "ok\n");
		} else {
			fprintf(out, "err cmd\n");
		}
flush:
		fflush(out);
	}
	fclose(in);
	fclose(out);
}

/* Serves one session on stdin/stdout and exits; no network listener.
 * Intended use from the host: ssh root@router /tmp/zsi-server */
int main(void)
{
	int mem = open("/dev/mem", O_RDWR | O_SYNC);
	if (mem < 0) { perror("/dev/mem"); return 1; }
	regs = mmap(NULL, REG_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, mem, REG_BASE);
	if (regs == MAP_FAILED) { perror("mmap"); return 1; }
	serve(0, 1);
	return 0;
}
