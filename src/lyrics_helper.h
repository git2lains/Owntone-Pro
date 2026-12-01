#ifndef __LYRICS_HELPER_H__
#define __LYRICS_HELPER_H__

#include <stdbool.h>
#include <stddef.h>

struct lyrics_result
{
  char *source;        /* "custom", "lrc", "embedded", "cached", "online", "none" */
  char *lyrics_base64; /* base64 of raw bytes, or NULL */
  char *lyrics_utf8;   /* UTF-8 string if valid UTF-8, or NULL */
  char *matched_path;  /* matched local/cache file path, or NULL */
};

void
lyrics_result_free(struct lyrics_result *res);

int
lyrics_resolve(int track_id,
               const char *media_path,
               int data_kind,
               const char *embedded_lyrics,
               const char *title,
               const char *artist,
               const char *album,
               int length_ms,
               bool allow_online,
               struct lyrics_result *out);

int
lyrics_save_custom(int track_id, const char *content);

#endif /* !__LYRICS_HELPER_H__ */
