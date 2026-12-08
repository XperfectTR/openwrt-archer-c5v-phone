/**
 * @file c5vfxs.c  baresip FXS phone module for the TP-Link Archer C5v
 *
 * Turns the analog phone port (kmod-c5v-fxs) into a SIP phone:
 *   off-hook -> dial tone, DTMF digits -> call, incoming call -> ring,
 *   off-hook while ringing -> answer, on-hook -> hang up.
 * It also provides the "c5vfxs" audio source/player used for the call.
 *
 * Config (/etc/baresip/config):
 *   c5vfxs_line      0          FXS line (sysfs lineN_*)
 *   c5vfxs_pcm       2          PCM channel (/dev/fxs-pcmN) of that line
 *   c5vfxs_dial_timeout 4       seconds after the last digit before dialing
 *   c5vfxs_cid       bell       caller ID after the first ring:
 *                               etsi (V.23 FSK), bell (Bell 202 FSK), off
 *   audio_player     c5vfxs,line
 *   audio_source     c5vfxs,line
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <re.h>
#include <rem.h>
#include <baresip.h>

#define SRATE		8000
#define FRAME		80		/* samples per 10 ms driver frame */
#define DTMF_N		160		/* 20 ms analysis block */
#define MAX_DIGITS	32
#define SYSFS		"/sys/devices/platform/c5v-fxs"

enum tone { TONE_NONE = 0, TONE_DIAL, TONE_RINGBACK, TONE_BUSY };
enum pstate { ST_IDLE, ST_DIALING, ST_CALLING, ST_INCALL, ST_RINGING, ST_DEAD };
enum mq_id { MQ_DIGIT_DOWN = 1, MQ_DIGIT_UP };

struct ausrc_st {
	ausrc_read_h *rh;
	void *arg;
	struct ausrc_prm prm;
	int16_t *buf;
	size_t sampc, pos;
};

struct auplay_st {
	auplay_write_h *wh;
	void *arg;
	struct auplay_prm prm;
	int16_t *buf;
	size_t sampc, pos;
};

static struct {
	uint32_t line, pcm, dial_timeout;
	int fd;
	thrd_t thread;
	atomic_bool run;
	mtx_t lock;			/* src/play attach vs I/O thread */
	struct ausrc_st *src;
	struct auplay_st *play;
	atomic_int tone;
	uint32_t tone_t;		/* samples into the cadence */
	double phase;

	/* caller ID FSK burst, played instead of tones (guarded by lock) */
	int16_t *cid_buf;
	size_t cid_len, cid_pos;
	char cid_mode[8];
	struct tmr tmr_cid;
	int rings;

	/* DTMF detector (I/O thread) */
	int16_t dbuf[DTMF_N];
	size_t dpos;
	char cur_key;
	int key_cnt;

	/* phone state (main thread) */
	struct mqueue *mq;
	struct tmr tmr_hook, tmr_dial, tmr_ring;
	enum pstate st;
	int hook;
	bool ring_on;
	char digits[MAX_DIGITS + 1];
	struct call *call;
	struct ua *ua;
} fx;

static struct ausrc *ausrc;
static struct auplay *auplay;

/* ---- line control via kmod-c5v-fxs sysfs ------------------------------ */

static void line_state(const char *state)
{
	char path[96];
	int fd;

	re_snprintf(path, sizeof(path), SYSFS "/line%u_state", fx.line);
	fd = open(path, O_WRONLY);
	if (fd < 0) {
		warning("c5vfxs: %s: %m\n", path, errno);
		return;
	}
	if (write(fd, state, strlen(state)) < 0)
		warning("c5vfxs: line state %s: %m\n", state, errno);
	close(fd);
}

static int read_hook(void)
{
	char path[96], c = '0';
	int fd;

	re_snprintf(path, sizeof(path), SYSFS "/line%u_hook", fx.line);
	fd = open(path, O_RDONLY);
	if (fd < 0)
		return -1;
	if (read(fd, &c, 1) != 1)
		c = '0';
	close(fd);
	return c == '1';
}

/* ---- tones (I/O thread) ----------------------------------------------- */

static void gen_tone(int16_t *s, size_t n)
{
	static const double hz = 450.0;	/* TR: dial/ringback/busy 450 Hz */
	int t = atomic_load(&fx.tone);
	size_t i;

	for (i = 0; i < n; i++, fx.tone_t++) {
		bool on;

		switch (t) {
		case TONE_DIAL:
			on = true;
			break;
		case TONE_RINGBACK:	/* 1 s on, 4 s off */
			on = (fx.tone_t % (5 * SRATE)) < SRATE;
			break;
		case TONE_BUSY:		/* 0.5 s on, 0.5 s off */
			on = (fx.tone_t % SRATE) < SRATE / 2;
			break;
		default:
			on = false;
		}
		s[i] = on ? (int16_t)(6000 * sin(fx.phase)) : 0;
		fx.phase += 2 * M_PI * hz / SRATE;
		if (fx.phase > 2 * M_PI)
			fx.phase -= 2 * M_PI;
	}
}

static void set_tone(enum tone t)
{
	if (atomic_load(&fx.tone) != (int)t)
		fx.tone_t = 0;
	atomic_store(&fx.tone, t);
}

/* ---- DTMF detection: Goertzel on 20 ms blocks (I/O thread) ------------- */

static double goertzel(const int16_t *x, size_t n, double f)
{
	double c = 2 * cos(2 * M_PI * f / SRATE), s1 = 0, s2 = 0;
	size_t i;

	for (i = 0; i < n; i++) {
		double s0 = x[i] + c * s1 - s2;
		s2 = s1;
		s1 = s0;
	}
	return s1 * s1 + s2 * s2 - c * s1 * s2;
}

static char dtmf_block(const int16_t *x, size_t n)
{
	static const double row[4] = { 697, 770, 852, 941 };
	static const double col[4] = { 1209, 1336, 1477, 1633 };
	static const char keys[4][5] = { "123A", "456B", "789C", "*0#D" };
	double pr[4], pc[4], e = 0, norm;
	int r = 0, c = 0, i;

	for (i = 0; i < (int)n; i++)
		e += (double)x[i] * x[i];
	if (e / n < 150.0 * 150.0)		/* too quiet */
		return 0;
	norm = n * e / 2;			/* pure tone at f -> ~1.0 */
	for (i = 0; i < 4; i++) {
		pr[i] = goertzel(x, n, row[i]) / norm;
		pc[i] = goertzel(x, n, col[i]) / norm;
		if (pr[i] > pr[r])
			r = i;
		if (pc[i] > pc[c])
			c = i;
	}
	if (pr[r] < 0.15 || pc[c] < 0.15 || pr[r] + pc[c] < 0.5)
		return 0;
	for (i = 0; i < 4; i++) {
		if ((i != r && pr[i] * 6 > pr[r]) || (i != c && pc[i] * 6 > pc[c]))
			return 0;
	}
	if (pr[r] > 6 * pc[c] || pc[c] > 6 * pr[r])	/* twist */
		return 0;
	return keys[r][c];
}

static void dtmf_feed(const int16_t *s, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		char k;

		fx.dbuf[fx.dpos++] = s[i];
		if (fx.dpos < DTMF_N)
			continue;
		fx.dpos = 0;
		k = dtmf_block(fx.dbuf, DTMF_N);
		if (k && k == fx.cur_key) {
			if (++fx.key_cnt == 2)	/* 40 ms stable -> key down */
				mqueue_push(fx.mq, MQ_DIGIT_DOWN, (void *)(intptr_t)k);
		}
		else {
			if (fx.cur_key && fx.key_cnt >= 2)
				mqueue_push(fx.mq, MQ_DIGIT_UP,
					    (void *)(intptr_t)fx.cur_key);
			fx.cur_key = k;
			fx.key_cnt = k ? 1 : 0;
		}
	}
}

/* ---- PCM I/O thread ------------------------------------------------------ */

static void play_fill(struct auplay_st *p, int16_t *out, size_t n)
{
	while (n) {
		size_t k;

		if (p->pos == p->sampc) {
			struct auframe af;

			auframe_init(&af, AUFMT_S16LE, p->buf, p->sampc,
				     p->prm.srate, p->prm.ch);
			p->wh(&af, p->arg);
			p->pos = 0;
		}
		k = min(n, p->sampc - p->pos);
		memcpy(out, p->buf + p->pos, k * 2);
		p->pos += k;
		out += k;
		n -= k;
	}
}

static void src_feed(struct ausrc_st *s, const int16_t *in, size_t n)
{
	while (n) {
		size_t k = min(n, s->sampc - s->pos);

		memcpy(s->buf + s->pos, in, k * 2);
		s->pos += k;
		in += k;
		n -= k;
		if (s->pos == s->sampc) {
			struct auframe af;

			auframe_init(&af, AUFMT_S16LE, s->buf, s->sampc,
				     s->prm.srate, s->prm.ch);
			s->rh(&af, s->arg);
			s->pos = 0;
		}
	}
}

static int io_thread(void *arg)
{
	int16_t rx[FRAME], tx[FRAME];
	(void)arg;

	/* ~40 ms of playout headroom */
	memset(tx, 0, sizeof(tx));
	for (int i = 0; i < 4; i++)
		(void)write(fx.fd, tx, sizeof(tx));

	while (atomic_load(&fx.run)) {
		size_t got = 0;

		while (got < sizeof(rx)) {
			ssize_t n = read(fx.fd, (uint8_t *)rx + got,
					 sizeof(rx) - got);
			if (n <= 0) {
				if (n < 0 && errno == EINTR)
					continue;
				warning("c5vfxs: pcm read: %m\n", errno);
				return 0;
			}
			got += n;
		}

		dtmf_feed(rx, FRAME);

		mtx_lock(&fx.lock);
		if (fx.src)
			src_feed(fx.src, rx, FRAME);
		if (fx.cid_buf && fx.cid_pos < fx.cid_len) {
			size_t k = min((size_t)FRAME, fx.cid_len - fx.cid_pos);

			memcpy(tx, fx.cid_buf + fx.cid_pos, k * 2);
			memset(tx + k, 0, (FRAME - k) * 2);
			fx.cid_pos += k;
		}
		else if (atomic_load(&fx.tone) != TONE_NONE)
			gen_tone(tx, FRAME);
		else if (fx.play)
			play_fill(fx.play, tx, FRAME);
		else
			memset(tx, 0, sizeof(tx));
		mtx_unlock(&fx.lock);

		if (write(fx.fd, tx, sizeof(tx)) < 0 && errno != EINTR)
			warning("c5vfxs: pcm write: %m\n", errno);
	}
	return 0;
}

/* ---- audio source / player ------------------------------------------------ */

static void src_destructor(void *arg)
{
	struct ausrc_st *st = arg;

	mtx_lock(&fx.lock);
	if (fx.src == st)
		fx.src = NULL;
	mtx_unlock(&fx.lock);
	mem_deref(st->buf);
}

static void play_destructor(void *arg)
{
	struct auplay_st *st = arg;

	mtx_lock(&fx.lock);
	if (fx.play == st)
		fx.play = NULL;
	mtx_unlock(&fx.lock);
	mem_deref(st->buf);
}

static int src_alloc(struct ausrc_st **stp, const struct ausrc *as,
		     struct ausrc_prm *prm, const char *device,
		     ausrc_read_h *rh, ausrc_error_h *errh, void *arg)
{
	struct ausrc_st *st;
	(void)as; (void)device; (void)errh;

	if (prm->srate != SRATE || prm->ch != 1 || prm->fmt != AUFMT_S16LE)
		return ENOTSUP;
	st = mem_zalloc(sizeof(*st), src_destructor);
	if (!st)
		return ENOMEM;
	st->rh = rh;
	st->arg = arg;
	st->prm = *prm;
	st->sampc = prm->srate * prm->ptime / 1000;
	st->buf = mem_zalloc(st->sampc * 2, NULL);
	if (!st->buf) {
		mem_deref(st);
		return ENOMEM;
	}
	mtx_lock(&fx.lock);
	fx.src = st;
	mtx_unlock(&fx.lock);
	*stp = st;
	return 0;
}

static int play_alloc(struct auplay_st **stp, const struct auplay *ap,
		      struct auplay_prm *prm, const char *device,
		      auplay_write_h *wh, void *arg)
{
	struct auplay_st *st;
	(void)ap; (void)device;

	if (prm->srate != SRATE || prm->ch != 1 || prm->fmt != AUFMT_S16LE)
		return ENOTSUP;
	st = mem_zalloc(sizeof(*st), play_destructor);
	if (!st)
		return ENOMEM;
	st->wh = wh;
	st->arg = arg;
	st->prm = *prm;
	st->sampc = prm->srate * prm->ptime / 1000;
	st->pos = st->sampc;
	st->buf = mem_zalloc(st->sampc * 2, NULL);
	if (!st->buf) {
		mem_deref(st);
		return ENOMEM;
	}
	mtx_lock(&fx.lock);
	fx.play = st;
	mtx_unlock(&fx.lock);
	*stp = st;
	return 0;
}

/* ---- caller ID: ETSI EN 300 659 / Bellcore MDMF over FSK ------------------- */

struct fsk {
	int16_t *v;
	size_t n, max;
	double phase, t;	/* t: fractional sample position */
	double f_mark, f_space;
};

static void fsk_bit(struct fsk *f, int bit)
{
	double hz = bit ? f->f_mark : f->f_space;

	f->t += (double)SRATE / 1200.0;
	while (f->t >= 1.0 && f->n < f->max) {
		f->v[f->n++] = (int16_t)(10000 * sin(f->phase));
		f->phase += 2 * M_PI * hz / SRATE;
		if (f->phase > 2 * M_PI)
			f->phase -= 2 * M_PI;
		f->t -= 1.0;
	}
}

static void fsk_byte(struct fsk *f, uint8_t b)
{
	int i;

	fsk_bit(f, 0);				/* start */
	for (i = 0; i < 8; i++)
		fsk_bit(f, (b >> i) & 1);	/* LSB first */
	fsk_bit(f, 1);				/* stop */
}

/* number: digits of the caller; name: optional display name */
static int cid_build(const char *number, const char *name)
{
	uint8_t msg[96];
	size_t len = 0, i, nl = strlen(number), ml;
	struct fsk f = { 0 };
	time_t now = time(NULL);
	struct tm tm;
	uint8_t sum = 0;
	char dt[9];

	if (!strcmp(fx.cid_mode, "off") || !nl)
		return 0;
	if (!strcmp(fx.cid_mode, "bell")) {
		f.f_mark = 1200;
		f.f_space = 2200;
	}
	else {
		f.f_mark = 1300;
		f.f_space = 2100;
	}
	nl = min(nl, (size_t)20);
	ml = name ? min(strlen(name), (size_t)20) : 0;

	localtime_r(&now, &tm);
	re_snprintf(dt, sizeof(dt), "%02d%02d%02d%02d", tm.tm_mon + 1,
		    tm.tm_mday, tm.tm_hour, tm.tm_min);

	msg[len++] = 0x80;			/* MDMF call setup */
	msg[len++] = 0;				/* length, below */
	msg[len++] = 0x01;			/* date & time */
	msg[len++] = 8;
	memcpy(msg + len, dt, 8);
	len += 8;
	msg[len++] = 0x02;			/* calling number */
	msg[len++] = (uint8_t)nl;
	memcpy(msg + len, number, nl);
	len += nl;
	if (ml) {
		msg[len++] = 0x07;		/* calling name */
		msg[len++] = (uint8_t)ml;
		memcpy(msg + len, name, ml);
		len += ml;
	}
	msg[1] = (uint8_t)(len - 2);
	for (i = 0; i < len; i++)
		sum += msg[i];
	msg[len++] = (uint8_t)(0x100 - sum);

	f.max = SRATE * 2;
	f.v = mem_zalloc(f.max * sizeof(int16_t), NULL);
	if (!f.v)
		return ENOMEM;
	for (i = 0; i < 300; i++)		/* channel seizure */
		fsk_bit(&f, i & 1);
	for (i = 0; i < 180; i++)		/* mark */
		fsk_bit(&f, 1);
	for (i = 0; i < len; i++)
		fsk_byte(&f, msg[i]);
	for (i = 0; i < 10; i++)
		fsk_bit(&f, 1);

	mtx_lock(&fx.lock);
	mem_deref(fx.cid_buf);
	fx.cid_buf = f.v;
	fx.cid_len = f.n;
	fx.cid_pos = f.n;			/* armed, not playing yet */
	mtx_unlock(&fx.lock);
	return 0;
}

static void cid_clear(void)
{
	tmr_cancel(&fx.tmr_cid);
	mtx_lock(&fx.lock);
	fx.cid_buf = mem_deref(fx.cid_buf);
	fx.cid_len = fx.cid_pos = 0;
	mtx_unlock(&fx.lock);
}

static void cid_done(void *arg)
{
	(void)arg;
	if (fx.st == ST_RINGING && !fx.ring_on)
		line_state("standby");
	info("c5vfxs: caller ID sent (%s)\n", fx.cid_mode);
	cid_clear();
}

static void cid_send(void *arg)
{
	size_t ms;
	(void)arg;

	if (fx.st != ST_RINGING || !fx.cid_buf)
		return;
	line_state("talk");			/* on-hook transmission */
	mtx_lock(&fx.lock);
	fx.cid_pos = 0;
	ms = fx.cid_len * 1000 / SRATE;
	mtx_unlock(&fx.lock);
	/* ~200 ms of PCM pipeline (DMA ring + fifo): keep OHT until it is out */
	tmr_start(&fx.tmr_cid, ms + 700, cid_done, NULL);
}

/* ---- phone state machine (main thread) ----------------------------------- */

static void ring_tick(void *arg);

static void go_idle(void)
{
	tmr_cancel(&fx.tmr_dial);
	tmr_cancel(&fx.tmr_ring);
	cid_clear();
	set_tone(TONE_NONE);
	fx.digits[0] = 0;
	fx.call = NULL;
	fx.ua = NULL;
	fx.st = ST_IDLE;
	line_state("standby");
}

static struct ua *first_ua(void)
{
	struct le *le = list_head(uag_list());

	return le ? le->data : NULL;
}

static void dial_now(void *arg)
{
	struct ua *ua = first_ua();
	struct pl pl;
	char *uri = NULL;
	int err;
	(void)arg;

	if (fx.st != ST_DIALING || !fx.digits[0])
		return;
	if (!ua) {
		warning("c5vfxs: no SIP account configured\n");
		set_tone(TONE_BUSY);
		fx.st = ST_DEAD;
		return;
	}
	pl_set_str(&pl, fx.digits);
	err = account_uri_complete_strdup(ua_account(ua), &uri, &pl);
	if (!err)
		err = ua_connect(ua, &fx.call, NULL, uri, VIDMODE_OFF);
	info("c5vfxs: dialing %s (%m)\n", uri ? uri : fx.digits, err);
	mem_deref(uri);
	if (err) {
		set_tone(TONE_BUSY);
		fx.st = ST_DEAD;
		return;
	}
	fx.ua = ua;
	fx.st = ST_CALLING;
}

static void on_digit(char key, bool down)
{
	if (fx.st == ST_INCALL && fx.call) {
		(void)call_send_digit(fx.call, down ? key : KEYCODE_REL);
		return;
	}
	if (!down || fx.st != ST_DIALING)
		return;
	set_tone(TONE_NONE);
	if (key == '#' && fx.digits[0]) {
		tmr_start(&fx.tmr_dial, 0, dial_now, NULL);
		return;
	}
	if (strlen(fx.digits) < MAX_DIGITS) {
		size_t l = strlen(fx.digits);

		fx.digits[l] = key;
		fx.digits[l + 1] = 0;
	}
	info("c5vfxs: digits '%s'\n", fx.digits);
	tmr_start(&fx.tmr_dial, fx.dial_timeout * 1000, dial_now, NULL);
}

static void mq_handler(int id, void *data, void *arg)
{
	(void)arg;
	on_digit((char)(intptr_t)data, id == MQ_DIGIT_DOWN);
}

static void ring_tick(void *arg)
{
	(void)arg;
	if (fx.st != ST_RINGING)
		return;
	fx.ring_on = !fx.ring_on;
	line_state(fx.ring_on ? "ring" : "standby");
	if (fx.ring_on)
		fx.rings++;
	else if (fx.rings == 1 && fx.cid_buf)	/* after the first ring */
		tmr_start(&fx.tmr_cid, 600, cid_send, NULL);
	tmr_start(&fx.tmr_ring, fx.ring_on ? 2000 : 4000, ring_tick, NULL);
}

static void hook_poll(void *arg)
{
	int h = read_hook();
	(void)arg;

	tmr_start(&fx.tmr_hook, 30, hook_poll, NULL);
	if (h < 0 || h == fx.hook)
		return;
	fx.hook = h;
	info("c5vfxs: %s-hook\n", h ? "off" : "on");

	if (h) {
		switch (fx.st) {
		case ST_IDLE:
			line_state("talk");
			fx.digits[0] = 0;
			set_tone(TONE_DIAL);
			fx.st = ST_DIALING;
			break;
		case ST_RINGING:
			tmr_cancel(&fx.tmr_ring);
			cid_clear();
			line_state("talk");
			if (fx.call && fx.ua &&
			    !ua_answer(fx.ua, fx.call, VIDMODE_OFF))
				fx.st = ST_INCALL;
			else
				go_idle();
			break;
		default:
			break;
		}
		return;
	}

	/* on-hook */
	if (fx.st == ST_RINGING)	/* ring pause reads as on-hook */
		return;
	if (fx.call && fx.ua)
		ua_hangup(fx.ua, fx.call, 0, NULL);
	go_idle();
}

static void event_handler(enum ua_event ev, struct bevent *event, void *arg)
{
	struct call *call = bevent_get_call(event);
	struct ua *ua = bevent_get_ua(event);
	(void)arg;

	switch (ev) {
	case UA_EVENT_REGISTER_OK:
	case UA_EVENT_REGISTER_FAIL:
		info("c5vfxs: SIP %s: %s %s\n",
		     ev == UA_EVENT_REGISTER_OK ? "registered" : "registration failed",
		     account_aor(ua_account(ua)), bevent_get_text(event));
		break;

	case UA_EVENT_SIPSESS_CONN: {
		const struct sip_msg *msg = bevent_get_msg(event);

		if (fx.st != ST_IDLE || fx.hook) {
			(void)sip_treply(NULL, uag_sip(), msg, 486, "Busy Here");
			bevent_stop(event);
			break;
		}
		(void)ua_accept(uag_find_msg(msg), msg);
		break;
	}
	case UA_EVENT_CALL_INCOMING:
		if (fx.st != ST_IDLE) {
			ua_hangup(ua, call, 486, "Busy Here");
			break;
		}
	{
		const char *uri = call_peeruri(call), *name = call_peername(call);
		char num[24];
		size_t n = 0;
		const char *p = uri ? strchr(uri, ':') : NULL;

		/* user part of sip:USER@host, digits and + only */
		for (p = p ? p + 1 : uri; p && *p && *p != '@' && *p != ';' &&
			     n < sizeof(num) - 1; p++)
			if ((*p >= '0' && *p <= '9') || *p == '+')
				num[n++] = *p;
		num[n] = 0;
		if (name && (!*name || !strcmp(name, num)))
			name = NULL;
		info("c5vfxs: incoming call from %s (%s)\n", uri, num);
		(void)cid_build(num, name);
	}
		fx.call = call;
		fx.ua = ua;
		fx.st = ST_RINGING;
		fx.ring_on = false;
		fx.rings = 0;
		ring_tick(NULL);
		break;

	case UA_EVENT_CALL_RINGING:
		if (call == fx.call)
			set_tone(TONE_RINGBACK);
		break;

	case UA_EVENT_CALL_PROGRESS:	/* early media from the network */
	case UA_EVENT_CALL_ESTABLISHED:
		if (call != fx.call)
			break;
		set_tone(TONE_NONE);
		if (ev == UA_EVENT_CALL_ESTABLISHED)
			fx.st = ST_INCALL;
		break;

	case UA_EVENT_CALL_CLOSED:
		if (call != fx.call)
			break;
		info("c5vfxs: call closed: %s\n", bevent_get_text(event));
		fx.call = NULL;
		if (fx.st == ST_RINGING) {
			go_idle();
		}
		else if (fx.hook) {
			set_tone(TONE_BUSY);
			fx.st = ST_DEAD;
		}
		else {
			go_idle();
		}
		break;

	default:
		break;
	}
}

/* ---- module ----------------------------------------------------------------- */

static int module_init(void)
{
	char dev[32];
	int err;

	fx.line = 0;
	fx.pcm = 2;
	fx.dial_timeout = 4;
	(void)conf_get_u32(conf_cur(), "c5vfxs_line", &fx.line);
	(void)conf_get_u32(conf_cur(), "c5vfxs_pcm", &fx.pcm);
	(void)conf_get_u32(conf_cur(), "c5vfxs_dial_timeout", &fx.dial_timeout);
	str_ncpy(fx.cid_mode, "bell", sizeof(fx.cid_mode));
	(void)conf_get_str(conf_cur(), "c5vfxs_cid", fx.cid_mode, sizeof(fx.cid_mode));

	re_snprintf(dev, sizeof(dev), "/dev/fxs-pcm%u", fx.pcm);
	fx.fd = open(dev, O_RDWR);
	if (fx.fd < 0) {
		warning("c5vfxs: %s: %m (is kmod-c5v-fxs loaded?)\n", dev, errno);
		return errno;
	}

	mtx_init(&fx.lock, mtx_plain);
	err = mqueue_alloc(&fx.mq, mq_handler, NULL);
	err |= ausrc_register(&ausrc, baresip_ausrcl(), "c5vfxs", src_alloc);
	err |= auplay_register(&auplay, baresip_auplayl(), "c5vfxs", play_alloc);
	err |= bevent_register(event_handler, NULL);
	if (err)
		return err;

	tmr_init(&fx.tmr_hook);
	tmr_init(&fx.tmr_dial);
	tmr_init(&fx.tmr_ring);
	tmr_init(&fx.tmr_cid);
	fx.hook = read_hook();
	fx.st = ST_IDLE;
	line_state("standby");
	if (fx.hook == 1) {		/* receiver already lifted */
		fx.hook = 0;
	}
	tmr_start(&fx.tmr_hook, 30, hook_poll, NULL);

	atomic_store(&fx.run, true);
	err = thread_create_name(&fx.thread, "c5vfxs", io_thread, NULL);
	if (err) {
		atomic_store(&fx.run, false);
		return err;
	}
	info("c5vfxs: line %u on %s ready\n", fx.line, dev);
	return 0;
}

static int module_close(void)
{
	bevent_unregister(event_handler);
	tmr_cancel(&fx.tmr_hook);
	tmr_cancel(&fx.tmr_dial);
	tmr_cancel(&fx.tmr_ring);
	cid_clear();
	if (atomic_load(&fx.run)) {
		atomic_store(&fx.run, false);
		thrd_join(fx.thread, NULL);
	}
	if (fx.fd >= 0)
		close(fx.fd);
	fx.fd = -1;
	line_state("standby");
	ausrc = mem_deref(ausrc);
	auplay = mem_deref(auplay);
	fx.mq = mem_deref(fx.mq);
	mtx_destroy(&fx.lock);
	return 0;
}

EXPORT_SYM const struct mod_export DECL_EXPORTS(c5vfxs) = {
	"c5vfxs",
	"application",
	module_init,
	module_close
};
