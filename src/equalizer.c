/*
 * 10-band graphic equalizer for OwnTone-Pro.
 *
 * Applied to the player's PCM output right before it is handed to the outputs,
 * so AirPlay devices and the browser stream (stream.mp3) share the same EQ.
 */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "logger.h"
#include "equalizer.h"

#define EQ_PATH "/var/cache/owntone/equalizer.json"
#define EQ_MAX_CHANNELS 8
#define EQ_Q 1.41

static const double eq_freqs[EQ_NUM_BANDS] = { 31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };

struct biquad
{
  double b0, b1, b2, a1, a2;
};

struct biquad_state
{
  double x1, x2, y1, y2;
};

/* Shared settings, protected by eq_lock; eq_generation bumps on every change */
static pthread_mutex_t eq_lock = PTHREAD_MUTEX_INITIALIZER;
static bool eq_enabled = false;
static double eq_preamp = 0.0;
static double eq_gains[EQ_NUM_BANDS];
static unsigned eq_generation = 1;
static bool eq_loaded = false;

/* Player-thread private copy */
static unsigned eq_local_generation = 0;
static bool eq_active = false;
static double eq_pre_lin = 1.0;
static int eq_local_rate = 0;
static int eq_local_channels = 0;
static struct biquad eq_coef[EQ_NUM_BANDS];
static bool eq_band_on[EQ_NUM_BANDS];
static struct biquad_state eq_state[EQ_MAX_CHANNELS][EQ_NUM_BANDS];

static double
clampd(double v, double lo, double hi)
{
  return v < lo ? lo : (v > hi ? hi : v);
}

static void
eq_save_locked(void)
{
  json_object *o = json_object_new_object();
  json_object *arr = json_object_new_array();
  char tmp[] = EQ_PATH ".tmp";
  FILE *fp;
  int i;

  json_object_object_add(o, "enabled", json_object_new_boolean(eq_enabled));
  json_object_object_add(o, "preamp", json_object_new_double(eq_preamp));
  for (i = 0; i < EQ_NUM_BANDS; i++)
    json_object_array_add(arr, json_object_new_double(eq_gains[i]));
  json_object_object_add(o, "bands", arr);

  fp = fopen(tmp, "w");
  if (fp)
    {
      fputs(json_object_to_json_string(o), fp);
      fclose(fp);
      if (rename(tmp, EQ_PATH) < 0)
	DPRINTF(E_LOG, L_PLAYER, "Could not save equalizer settings\n");
    }
  else
    DPRINTF(E_LOG, L_PLAYER, "Could not write %s\n", tmp);

  json_object_put(o);
}

/* Must be called with eq_lock held; request fields are all optional */
static int
eq_apply(json_object *req, bool *changed)
{
  json_object *v;
  double gains[EQ_NUM_BANDS];
  int i;

  if (!req || !json_object_is_type(req, json_type_object))
    return -1;

  memcpy(gains, eq_gains, sizeof(gains));

  if (json_object_object_get_ex(req, "bands", &v))
    {
      if (!json_object_is_type(v, json_type_array) || json_object_array_length(v) != EQ_NUM_BANDS)
	return -1;
      for (i = 0; i < EQ_NUM_BANDS; i++)
	gains[i] = clampd(json_object_get_double(json_object_array_get_idx(v, i)), -EQ_MAX_GAIN_DB, EQ_MAX_GAIN_DB);
    }

  if (json_object_object_get_ex(req, "enabled", &v))
    eq_enabled = json_object_get_boolean(v);
  if (json_object_object_get_ex(req, "preamp", &v))
    eq_preamp = clampd(json_object_get_double(v), -EQ_MAX_GAIN_DB, EQ_MAX_GAIN_DB);

  memcpy(eq_gains, gains, sizeof(gains));
  eq_generation++;
  *changed = true;
  return 0;
}

void
equalizer_init(void)
{
  json_object *o;
  bool changed = false;

  pthread_mutex_lock(&eq_lock);
  if (!eq_loaded)
    {
      eq_loaded = true;
      o = json_object_from_file(EQ_PATH);
      if (o)
	{
	  eq_apply(o, &changed);
	  json_object_put(o);
	}
    }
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
  pthread_mutex_unlock(&eq_lock);

  json_object_object_add(o, "bands", bands);
  json_object_object_add(o, "frequencies", freqs);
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

static void
eq_refresh(int sample_rate, int channels)
{
  double gains[EQ_NUM_BANDS];
  double preamp;
  bool enabled;
  bool any = false;
  unsigned gen;
  int i;

  pthread_mutex_lock(&eq_lock);
  gen = eq_generation;
  enabled = eq_enabled;
  preamp = eq_preamp;
  memcpy(gains, eq_gains, sizeof(gains));
  pthread_mutex_unlock(&eq_lock);

  for (i = 0; i < EQ_NUM_BANDS; i++)
    {
      eq_band_on[i] = (fabs(gains[i]) >= 0.05) && (eq_freqs[i] < 0.45 * sample_rate);
      if (eq_band_on[i])
	{
	  eq_calc_peaking(&eq_coef[i], sample_rate, eq_freqs[i], gains[i]);
	  any = true;
	}
    }

  eq_pre_lin = pow(10.0, preamp / 20.0);
  eq_active = enabled && (any || fabs(preamp) >= 0.05);
  eq_local_generation = gen;
  eq_local_rate = sample_rate;
  eq_local_channels = channels;
  memset(eq_state, 0, sizeof(eq_state));
}

void
equalizer_process(uint8_t *buf, size_t nbytes, int sample_rate, int bits_per_sample, int channels)
{
  size_t frames;
  size_t n;
  int c;
  int b;
  unsigned gen;

  if (!buf || sample_rate <= 0 || channels <= 0 || channels > EQ_MAX_CHANNELS)
    return;
  if (bits_per_sample != 16 && bits_per_sample != 32)
    return;

  if (!eq_loaded)
    equalizer_init();

  pthread_mutex_lock(&eq_lock);
  gen = eq_generation;
  pthread_mutex_unlock(&eq_lock);

  if (gen != eq_local_generation || sample_rate != eq_local_rate || channels != eq_local_channels)
    eq_refresh(sample_rate, channels);

  if (!eq_active)
    return;

  frames = nbytes / (size_t)(channels * bits_per_sample / 8);

  for (n = 0; n < frames; n++)
    {
      for (c = 0; c < channels; c++)
	{
	  double x;
	  double scale = (bits_per_sample == 16) ? 32768.0 : 2147483648.0;

	  if (bits_per_sample == 16)
	    x = ((int16_t *)buf)[n * channels + c] / scale;
	  else
	    x = ((int32_t *)buf)[n * channels + c] / scale;

	  x *= eq_pre_lin;

	  for (b = 0; b < EQ_NUM_BANDS; b++)
	    {
	      struct biquad_state *s;
	      struct biquad *k;
	      double y;

	      if (!eq_band_on[b])
		continue;
	      s = &eq_state[c][b];
	      k = &eq_coef[b];
	      y = k->b0 * x + k->b1 * s->x1 + k->b2 * s->x2 - k->a1 * s->y1 - k->a2 * s->y2;
	      s->x2 = s->x1;
	      s->x1 = x;
	      s->y2 = s->y1;
	      s->y1 = y;
	      x = y;
	    }

	  /* Soft-guard against clipping */
	  x = clampd(x, -1.0, 1.0);

	  if (bits_per_sample == 16)
	    ((int16_t *)buf)[n * channels + c] = (int16_t)lrint(clampd(x * 32767.0, -32768.0, 32767.0));
	  else
	    ((int32_t *)buf)[n * channels + c] = (int32_t)llrint(clampd(x * 2147483647.0, -2147483648.0, 2147483647.0));
	}
    }
}
