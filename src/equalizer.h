#ifndef __EQUALIZER_H__
#define __EQUALIZER_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <json.h>

#define EQ_NUM_BANDS 10
#define EQ_MAX_GAIN_DB 12.0
#define EQ_MAX_PCT 100.0

/* Load persisted settings (if any). Safe to call multiple times. */
void
equalizer_init(void);

/*
 * Returns full JSON state:
 * { enabled, preamp, bands:[10], frequencies:[10],
 *   clarity, bass_boost, reverb, dynamic_boost, surround, balance }
 * Caller frees with json_object_put().
 */
json_object *
equalizer_get_json(void);

/* Applies any subset of fields from request and persists. Returns 0 or -1 on invalid input. */
int
equalizer_set_json(json_object *request);

/* In-place processing of interleaved PCM (16, 24, or 32 bit signed LE). Player thread only. */
void
equalizer_process(uint8_t *buf, size_t nbytes, int sample_rate, int bits_per_sample, int channels);

#endif /* !__EQUALIZER_H__ */
