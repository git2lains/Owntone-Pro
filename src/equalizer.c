/*
 * 10-band graphic equalizer & DSP audio effects engine for OwnTone-Pro.
 *
 * Applied to the player's PCM output right before it is handed to the outputs,
 * so AirPlay speakers and the browser HTTP stream (stream.mp3) share the same
 * equalizer and effects in real time.
 */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "logger.h"
#include "equalizer.h"

#ifndef M_PI
# define M_PI 3.14159265358979323846
#endif

#define EQ_PRIMARY_PATH  "/var/cache/owntone/equalizer.json"
#define EQ_FALLBACK_PATH CONFDIR "/equalizer.json"
#define EQ_MAX_CHANNELS  8
#define EQ_Q             1.41421356
#define EQ_SHELF_SLOPE   0.9

/* Schroeder reverb network parameters (static allocation, supports up to 192 kHz) */
#define REV_COMBS        4
#define REV_ALLPASSES    2
#define REV_COMB_MAX     8192
#define REV_AP_MAX       2048

static const double eq_freqs[EQ_NUM_BANDS] = { 31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };

struct biquad
{
  double b0, b1, b2, a1, a2;
};

/* Transposed Direct Form II state: steady-state is 0 for unity gain, avoids clicks on live updates */
struct biquad_state
{
  double z1, z2;
};

struct reverb_chan
{
  double comb_buf[REV_COMBS][REV_COMB_MAX];
  int comb_idx[REV_COMBS];
  double comb_lp[REV_COMBS];
  double ap_buf[REV_ALLPASSES][REV_AP_MAX];
  int ap_idx[REV_ALLPASSES];
};

/* Shared settings, protected by eq_lock; eq_generation bumps on every change */
static pthread_mutex_t eq_lock = PTHREAD_MUTEX_INITIALIZER;
static bool eq_enabled = false;
static double eq_preamp = 0.0;
static double eq_gains[EQ_NUM_BANDS];
static double eq_clarity = 0.0;       /* 0..100 */
static double eq_bass_boost = 0.0;    /* 0..100 */
static double eq_reverb = 0.0;        /* 0..100 */
static double eq_dynamic_boost = 0.0; /* 0..100 */
static double eq_surround = 0.0;      /* 0..100 */
static double eq_balance = 0.0;       /* -100..+100 */
static unsigned eq_generation = 1;
static bool eq_loaded = false;

/* Player-thread private state (only touched from player thread) */
static unsigned eq_local_generation = 0;
static bool eq_active = false;
static int eq_local_rate = 0;
static int eq_local_channels = 0;
static double eq_pre_lin = 1.0;

static struct biquad eq_coef[EQ_NUM_BANDS];
static bool eq_band_on[EQ_NUM_BANDS];
static struct biquad_state eq_state[EQ_MAX_CHANNELS][EQ_NUM_BANDS];

static struct biquad eq_bass_coef;
static bool eq_bass_on = false;
static struct biquad_state eq_bass_state[EQ_MAX_CHANNELS];

static struct biquad eq_clarity_coef;
static bool eq_clarity_on = false;
static struct biquad_state eq_clarity_state[EQ_MAX_CHANNELS];
static double eq_clarity_amt = 0.0;

static double eq_reverb_amt = 0.0;
static bool eq_reverb_on = false;
static int rev_comb_len[REV_COMBS];
static int rev_ap_len[REV_ALLPASSES];
static struct reverb_chan rev_chan[2];

static double eq_dyn_amt = 0.0;
static double eq_dyn_env = 0.0;

static double eq_surround_amt = 0.0;
static double eq_bal_left = 1.0;
static double eq_bal_right = 1.0;

static inline double
clampd(double v, double lo, double hi)
{
  return v < lo ? lo : (v > hi ? hi : v);
}

static int
write_json_atomic(const char *path, json_object *o)
{
  char tmp[512];
  FILE *fp;

  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  fp = fopen(tmp, "w");
  if (!fp)
    return -1;

  fputs(json_object_to_json_string(o), fp);
  if (fclose(fp) != 0)
    {
      unlink(tmp);
      return -1;
    }

  if (rename(tmp, path) < 0)
    {
      unlink(tmp);
      return -1;
    }

  return 0;
}

static void
eq_save_locked(void)
{
  json_object *o = json_object_new_object();
  json_object *arr = json_object_new_array();
  int i;

  json_object_object_add(o, "enabled", json_object_new_boolean(eq_enabled));
  json_object_object_add(o, "preamp", json_object_new_double(eq_preamp));
  for (i = 0; i < EQ_NUM_BANDS; i++)
    json_object_array_add(arr, json_object_new_double(eq_gains[i]));
  json_object_object_add(o, "bands", arr);
  json_object_object_add(o, "clarity", json_object_new_double(eq_clarity));
  json_object_object_add(o, "bass_boost", json_object_new_double(eq_bass_boost));
  json_object_object_add(o, "reverb", json_object_new_double(eq_reverb));
  json_object_object_add(o, "dynamic_boost", json_object_new_double(eq_dynamic_boost));
  json_object_object_add(o, "surround", json_object_new_double(eq_surround));
  json_object_object_add(o, "balance", json_object_new_double(eq_balance));

  if (write_json_atomic(EQ_PRIMARY_PATH, o) < 0)
    {
      if (write_json_atomic(EQ_FALLBACK_PATH, o) < 0)
	DPRINTF(E_LOG, L_PLAYER, "Could not save equalizer settings (%s / %s)\n", EQ_PRIMARY_PATH, EQ_FALLBACK_PATH);
    }

  json_object_put(o);
}

static bool
json_get_num(json_object *req, const char *key, double lo, double hi, double *out)
{
  json_object *v;

  if (!json_object_object_get_ex(req, key, &v))
    return true;
  if (!json_object_is_type(v, json_type_double) && !json_object_is_type(v, json_type_int))
    return false;

  *out = clampd(json_object_get_double(v), lo, hi);
  return true;
}

/* Must be called with eq_lock held; request fields are all optional */
static int
eq_apply(json_object *req, bool *changed)
{
  json_object *v;
  double gains[EQ_NUM_BANDS];
  double preamp = eq_preamp;
  double clarity = eq_clarity;
  double bass_boost = eq_bass_boost;
  double reverb = eq_reverb;
  double dynamic_boost = eq_dynamic_boost;
  double surround = eq_surround;
  double balance = eq_balance;
  int i;

  if (!req || !json_object_is_type(req, json_type_object))
    return -1;

  memcpy(gains, eq_gains, sizeof(gains));

  if (json_object_object_get_ex(req, "bands", &v))
    {
      if (!json_object_is_type(v, json_type_array) || json_object_array_length(v) != EQ_NUM_BANDS)
	return -1;
      for (i = 0; i < EQ_NUM_BANDS; i++)
	{
	  json_object *item = json_object_array_get_idx(v, i);
	  if (!json_object_is_type(item, json_type_double) && !json_object_is_type(item, json_type_int))
	    return -1;
	  gains[i] = clampd(json_object_get_double(item), -EQ_MAX_GAIN_DB, EQ_MAX_GAIN_DB);
	}
    }

  if (!json_get_num(req, "preamp", -EQ_MAX_GAIN_DB, EQ_MAX_GAIN_DB, &preamp))
    return -1;
  if (!json_get_num(req, "clarity", 0.0, EQ_MAX_PCT, &clarity))
    return -1;
  if (!json_get_num(req, "bass_boost", 0.0, EQ_MAX_PCT, &bass_boost))
    return -1;
  if (!json_get_num(req, "reverb", 0.0, EQ_MAX_PCT, &reverb))
    return -1;
  if (!json_get_num(req, "dynamic_boost", 0.0, EQ_MAX_PCT, &dynamic_boost))
    return -1;
  if (!json_get_num(req, "surround", 0.0, EQ_MAX_PCT, &surround))
    return -1;
  if (!json_get_num(req, "balance", -EQ_MAX_PCT, EQ_MAX_PCT, &balance))
    return -1;

  if (json_object_object_get_ex(req, "enabled", &v))
    eq_enabled = json_object_get_boolean(v);

  memcpy(eq_gains, gains, sizeof(gains));
  eq_preamp = preamp;
  eq_clarity = clarity;
  eq_bass_boost = bass_boost;
  eq_reverb = reverb;
  eq_dynamic_boost = dynamic_boost;
  eq_surround = surround;
  eq_balance = balance;

  eq_generation++;
  *changed = true;
  return 0;
}

/* Must be called with eq_lock held */
static void
eq_load_locked(void)
{
  json_object *o;
  bool changed = false;

  if (eq_loaded)
    return;

  eq_loaded = true;
  o = json_object_from_file(EQ_PRIMARY_PATH);
  if (!o)
    o = json_object_from_file(EQ_FALLBACK_PATH);
  if (o)
    {
      eq_apply(o, &changed);
      json_object_put(o);
    }
}

void
equalizer_init(void)
{
  pthread_mutex_lock(&eq_lock);
  eq_load_locked();
  pthread_mutex_unlock(&eq_lock);
}

json_object *
equalizer_get_json(void)
{
  json_object *o = json_object_new_object();
  json_object *bands = json_object_new_array();
  json_object *freqs = json_object_new_array();
  int i;

  equalizer_init();

  pthread_mutex_lock(&eq_lock);
  json_object_object_add(o, "enabled", json_object_new_boolean(eq_enabled));
  json_object_object_add(o, "preamp", json_object_new_double(eq_preamp));
  for (i = 0; i < EQ_NUM_BANDS; i++)
    {
      json_object_array_add(bands, json_object_new_double(eq_gains[i]));
      json_object_array_add(freqs, json_object_new_double(eq_freqs[i]));
    }
  json_object_object_add(o, "bands", bands);
  json_object_object_add(o, "frequencies", freqs);
  json_object_object_add(o, "clarity", json_object_new_double(eq_clarity));
  json_object_object_add(o, "bass_boost", json_object_new_double(eq_bass_boost));
  json_object_object_add(o, "reverb", json_object_new_double(eq_reverb));
  json_object_object_add(o, "dynamic_boost", json_object_new_double(eq_dynamic_boost));
  json_object_object_add(o, "surround", json_object_new_double(eq_surround));
  json_object_object_add(o, "balance", json_object_new_double(eq_balance));
  pthread_mutex_unlock(&eq_lock);

  return o;
}

int
equalizer_set_json(json_object *request)
{
  bool changed = false;
  int ret;

  equalizer_init();

  pthread_mutex_lock(&eq_lock);
  ret = eq_apply(request, &changed);
  if (ret == 0 && changed)
    eq_save_locked();
  pthread_mutex_unlock(&eq_lock);

  return ret;
}

/* RBJ peaking EQ coefficients */
static void
eq_calc_peaking(struct biquad *c, double fs, double f0, double gain_db)
{
  double A = pow(10.0, gain_db / 40.0);
  double w0 = 2.0 * M_PI * f0 / fs;
  double alpha = sin(w0) / (2.0 * EQ_Q);
  double cw = cos(w0);
  double a0 = 1.0 + alpha / A;

  c->b0 = (1.0 + alpha * A) / a0;
  c->b1 = (-2.0 * cw) / a0;
  c->b2 = (1.0 - alpha * A) / a0;
  c->a1 = (-2.0 * cw) / a0;
  c->a2 = (1.0 - alpha / A) / a0;
}

/* RBJ low-shelf / high-shelf coefficients */
static void
eq_calc_shelf(struct biquad *c, double fs, double f0, double gain_db, bool high_shelf)
{
  double A = pow(10.0, gain_db / 40.0);
  double w0 = 2.0 * M_PI * f0 / fs;
  double sw = sin(w0);
  double cw = cos(w0);
  double alpha = (sw / 2.0) * sqrt((A + 1.0 / A) * (1.0 / EQ_SHELF_SLOPE - 1.0) + 2.0);
  double beta = 2.0 * sqrt(A) * alpha;
  double a0;

  if (high_shelf)
    {
      a0 = (A + 1.0) - (A - 1.0) * cw + beta;
      c->b0 = (A * ((A + 1.0) + (A - 1.0) * cw + beta)) / a0;
      c->b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0;
      c->b2 = (A * ((A + 1.0) + (A - 1.0) * cw - beta)) / a0;
      c->a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0;
      c->a2 = ((A + 1.0) - (A - 1.0) * cw - beta) / a0;
    }
  else
    {
      a0 = (A + 1.0) + (A - 1.0) * cw + beta;
      c->b0 = (A * ((A + 1.0) - (A - 1.0) * cw + beta)) / a0;
      c->b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cw)) / a0;
      c->b2 = (A * ((A + 1.0) - (A - 1.0) * cw - beta)) / a0;
      c->a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cw)) / a0;
      c->a2 = ((A + 1.0) + (A - 1.0) * cw - beta) / a0;
    }
}

static inline double
biquad_step(const struct biquad *k, struct biquad_state *s, double x)
{
  double y = k->b0 * x + s->z1;

  s->z1 = k->b1 * x - k->a1 * y + s->z2;
  s->z2 = k->b2 * x - k->a2 * y;
  return y;
}

static void
reverb_setup_lengths(int sample_rate)
{
  /* Classic Freeverb/Schroeder prime-spaced tuning scaled from 44.1 kHz */
  static const int base_comb[REV_COMBS] = { 1116, 1277, 1422, 1617 };
  static const int base_ap[REV_ALLPASSES] = { 556, 341 };
  double ratio = (double)sample_rate / 44100.0;
  int i;

  for (i = 0; i < REV_COMBS; i++)
    {
      int len = (int)lrint(base_comb[i] * ratio);
      if (len < 16)
	len = 16;
      if (len >= REV_COMB_MAX)
	len = REV_COMB_MAX - 1;
      rev_comb_len[i] = len;
    }
  for (i = 0; i < REV_ALLPASSES; i++)
    {
      int len = (int)lrint(base_ap[i] * ratio);
      if (len < 8)
	len = 8;
      if (len >= REV_AP_MAX)
	len = REV_AP_MAX - 1;
      rev_ap_len[i] = len;
    }
}

static double
reverb_process_sample(int ch, double in, double wet)
{
  static const double comb_fb = 0.805;
  static const double damp1 = 0.25;
  static const double damp2 = 0.75;
  static const double ap_fb = 0.5;
  struct reverb_chan *rc = &rev_chan[ch & 1];
  /* Stereo spread offset on right channel */
  int spread = (ch & 1) ? 23 : 0;
  double out = 0.0;
  int i;

  for (i = 0; i < REV_COMBS; i++)
    {
      int len = rev_comb_len[i] + spread;
      int idx;
      double buf_out;

      if (len >= REV_COMB_MAX)
	len = REV_COMB_MAX - 1;
      idx = rc->comb_idx[i];
      buf_out = rc->comb_buf[i][idx];
      rc->comb_lp[i] = buf_out * damp2 + rc->comb_lp[i] * damp1;
      rc->comb_buf[i][idx] = in * 0.22 + rc->comb_lp[i] * comb_fb;
      idx++;
      if (idx >= len)
	idx = 0;
      rc->comb_idx[i] = idx;
      out += buf_out;
    }

  for (i = 0; i < REV_ALLPASSES; i++)
    {
      int len = rev_ap_len[i] + spread;
      int idx;
      double buf_out;
      double y;

      if (len >= REV_AP_MAX)
	len = REV_AP_MAX - 1;
      idx = rc->ap_idx[i];
      buf_out = rc->ap_buf[i][idx];
      y = -out + buf_out;
      rc->ap_buf[i][idx] = out + buf_out * ap_fb;
      idx++;
      if (idx >= len)
	idx = 0;
      rc->ap_idx[i] = idx;
      out = y;
    }

  return in * (1.0 - 0.25 * wet) + out * (0.45 * wet);
}

static void
eq_reset_all_states(void)
{
  memset(eq_state, 0, sizeof(eq_state));
  memset(eq_bass_state, 0, sizeof(eq_bass_state));
  memset(eq_clarity_state, 0, sizeof(eq_clarity_state));
  memset(rev_chan, 0, sizeof(rev_chan));
  eq_dyn_env = 0.0;
}

static void
eq_refresh(int sample_rate, int channels)
{
  double gains[EQ_NUM_BANDS];
  double preamp, clarity, bass_boost, reverb, dynamic_boost, surround, balance;
  bool enabled;
  bool any_band = false;
  bool format_changed;
  bool was_active = eq_active;
  bool was_reverb_on = eq_reverb_on;
  unsigned gen;
  int i, c;

  pthread_mutex_lock(&eq_lock);
  eq_load_locked();
  gen = eq_generation;
  enabled = eq_enabled;
  preamp = eq_preamp;
  memcpy(gains, eq_gains, sizeof(gains));
  clarity = eq_clarity;
  bass_boost = eq_bass_boost;
  reverb = eq_reverb;
  dynamic_boost = eq_dynamic_boost;
  surround = eq_surround;
  balance = eq_balance;
  pthread_mutex_unlock(&eq_lock);

  format_changed = (sample_rate != eq_local_rate) || (channels != eq_local_channels);

  for (i = 0; i < EQ_NUM_BANDS; i++)
    {
      bool on = (fabs(gains[i]) >= 0.05) && (eq_freqs[i] < 0.45 * sample_rate);
      if (on)
	{
	  eq_calc_peaking(&eq_coef[i], sample_rate, eq_freqs[i], gains[i]);
	  any_band = true;
	}
      else if (eq_band_on[i])
	{
	  for (c = 0; c < EQ_MAX_CHANNELS; c++)
	    {
	      eq_state[c][i].z1 = 0.0;
	      eq_state[c][i].z2 = 0.0;
	    }
	}
      eq_band_on[i] = on;
    }

  /* Bass boost: 85 Hz low-shelf up to +9 dB */
  if (bass_boost >= 0.5 && 85.0 < 0.45 * sample_rate)
    {
      eq_calc_shelf(&eq_bass_coef, sample_rate, 85.0, (bass_boost / 100.0) * 9.0, false);
      eq_bass_on = true;
    }
  else
    {
      if (eq_bass_on)
	memset(eq_bass_state, 0, sizeof(eq_bass_state));
      eq_bass_on = false;
    }

  /* Clarity (high fidelity): 6500 Hz high-shelf up to +6 dB + gentle odd harmonic exciter */
  eq_clarity_amt = clarity / 100.0;
  if (clarity >= 0.5 && 6500.0 < 0.45 * sample_rate)
    {
      eq_calc_shelf(&eq_clarity_coef, sample_rate, 6500.0, eq_clarity_amt * 6.0, true);
      eq_clarity_on = true;
    }
  else
    {
      if (eq_clarity_on)
	memset(eq_clarity_state, 0, sizeof(eq_clarity_state));
      eq_clarity_on = false;
    }

  eq_reverb_amt = reverb / 100.0;
  eq_reverb_on = (reverb >= 0.5);
  eq_dyn_amt = dynamic_boost / 100.0;
  eq_surround_amt = surround / 100.0;

  if (balance < -0.5)
    {
      eq_bal_left = 1.0;
      eq_bal_right = 1.0 - (-balance / 100.0);
    }
  else if (balance > 0.5)
    {
      eq_bal_left = 1.0 - (balance / 100.0);
      eq_bal_right = 1.0;
    }
  else
    {
      eq_bal_left = 1.0;
      eq_bal_right = 1.0;
    }

  eq_pre_lin = pow(10.0, preamp / 20.0);
  eq_active = enabled && (any_band
			  || fabs(preamp) >= 0.05
			  || eq_bass_on
			  || eq_clarity_on
			  || eq_reverb_on
			  || dynamic_boost >= 0.5
			  || surround >= 0.5
			  || fabs(balance) >= 0.5);

  if (format_changed)
    reverb_setup_lengths(sample_rate);

  /* Only zero filter memory on format change or transition from bypass -> active (avoids live slider clicks) */
  if (format_changed || (!was_active && eq_active))
    eq_reset_all_states();
  else if (!was_reverb_on && eq_reverb_on)
    memset(rev_chan, 0, sizeof(rev_chan));

  eq_local_generation = gen;
  eq_local_rate = sample_rate;
  eq_local_channels = channels;
}

static inline double
read_pcm_sample(const uint8_t *buf, size_t idx, int bits_per_sample)
{
  if (bits_per_sample == 16)
    return ((const int16_t *)buf)[idx] / 32768.0;
  if (bits_per_sample == 24)
    {
      const uint8_t *p = buf + idx * 3;
      int32_t v = (int32_t)p[0] | ((int32_t)p[1] << 8) | ((int32_t)(int8_t)p[2] << 16);
      return v / 8388608.0;
    }
  return ((const int32_t *)buf)[idx] / 2147483648.0;
}

static inline void
write_pcm_sample(uint8_t *buf, size_t idx, int bits_per_sample, double x)
{
  /* Soft-knee limiter above 0.95 to preserve headroom without harsh clipping */
  if (x > 0.95)
    x = 0.95 + 0.05 * tanh((x - 0.95) / 0.05);
  else if (x < -0.95)
    x = -0.95 + 0.05 * tanh((x + 0.95) / 0.05);

  if (bits_per_sample == 16)
    ((int16_t *)buf)[idx] = (int16_t)lrint(clampd(x * 32767.0, -32768.0, 32767.0));
  else if (bits_per_sample == 24)
    {
      uint8_t *p = buf + idx * 3;
      int32_t v = (int32_t)lrint(clampd(x * 8388607.0, -8388608.0, 8388607.0));
      p[0] = (uint8_t)(v & 0xff);
      p[1] = (uint8_t)((v >> 8) & 0xff);
      p[2] = (uint8_t)((v >> 16) & 0xff);
    }
  else
    ((int32_t *)buf)[idx] = (int32_t)llrint(clampd(x * 2147483647.0, -2147483648.0, 2147483647.0));
}

void
equalizer_process(uint8_t *buf, size_t nbytes, int sample_rate, int bits_per_sample, int channels)
{
  size_t frames;
  size_t n;
  int c, b;
  unsigned gen;

  if (!buf || sample_rate <= 0 || channels <= 0 || channels > EQ_MAX_CHANNELS)
    return;
  if (bits_per_sample != 16 && bits_per_sample != 24 && bits_per_sample != 32)
    return;

  pthread_mutex_lock(&eq_lock);
  eq_load_locked();
  gen = eq_generation;
  pthread_mutex_unlock(&eq_lock);

  if (gen != eq_local_generation || sample_rate != eq_local_rate || channels != eq_local_channels)
    eq_refresh(sample_rate, channels);

  if (!eq_active)
    return;

  frames = nbytes / (size_t)(channels * (bits_per_sample / 8));

  for (n = 0; n < frames; n++)
    {
      double frame_vals[EQ_MAX_CHANNELS];
      double peak = 0.0;

      for (c = 0; c < channels; c++)
	{
	  double x = read_pcm_sample(buf, n * (size_t)channels + (size_t)c, bits_per_sample);

	  x *= eq_pre_lin;

	  for (b = 0; b < EQ_NUM_BANDS; b++)
	    {
	      if (eq_band_on[b])
		x = biquad_step(&eq_coef[b], &eq_state[c][b], x);
	    }

	  if (eq_bass_on)
	    x = biquad_step(&eq_bass_coef, &eq_bass_state[c], x);

	  if (eq_clarity_on)
	    {
	      double hp = biquad_step(&eq_clarity_coef, &eq_clarity_state[c], x);
	      /* Gentle soft-saturation harmonic excitation blended at low level */
	      x = hp + (0.04 * eq_clarity_amt) * (hp - hp * hp * hp);
	    }

	  if (eq_reverb_on && c < 2)
	    x = reverb_process_sample(c, x, eq_reverb_amt);

	  if (fabs(x) > peak)
	    peak = fabs(x);

	  frame_vals[c] = x;
	}

      /* Dynamic boost: envelope follower + gentle upward loudness boost with soft compression */
      if (eq_dyn_amt > 0.005)
	{
	  double coeff = (peak > eq_dyn_env) ? 0.02 : 0.0005;
	  double boost;
	  eq_dyn_env += coeff * (peak - eq_dyn_env);
	  boost = 1.0 + (0.65 * eq_dyn_amt) / (1.0 + 4.0 * eq_dyn_env);
	  for (c = 0; c < channels; c++)
	    frame_vals[c] *= boost;
	}

      /* Surround widening (Mid-Side) and L/R channel balance for stereo frames */
      if (channels == 2)
	{
	  if (eq_surround_amt > 0.005)
	    {
	      double mid = 0.5 * (frame_vals[0] + frame_vals[1]);
	      double side = 0.5 * (frame_vals[0] - frame_vals[1]);
	      double width = 1.0 + 0.85 * eq_surround_amt;
	      double norm = 1.0 / (1.0 + 0.25 * eq_surround_amt);
	      side *= width;
	      frame_vals[0] = (mid + side) * norm;
	      frame_vals[1] = (mid - side) * norm;
	    }

	  frame_vals[0] *= eq_bal_left;
	  frame_vals[1] *= eq_bal_right;
	}

      for (c = 0; c < channels; c++)
	write_pcm_sample(buf, n * (size_t)channels + (size_t)c, bits_per_sample, frame_vals[c]);
    }
}
