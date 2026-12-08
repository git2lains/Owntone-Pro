/*
 * Multi-tier lyrics resolution, caching and online matching helper for OwnTone-Pro
 */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <libgen.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <curl/curl.h>
#include <json.h>

#include "conffile.h"
#include "db.h"
#include "logger.h"
#include "lyrics_helper.h"
#include "misc.h"

#define LYRICS_MAX_FILE_BYTES (512 * 1024)
#define LYRICS_MAX_HTTP_BYTES (512 * 1024)
#define LYRICS_DEFAULT_CACHE_DIR "/var/cache/owntone/lyrics"

struct curl_mem_buf
{
  char *data;
  size_t len;
  size_t cap;
};

static size_t
curl_mem_write_cb(void *ptr, size_t size, size_t nmemb, void *userdata)
{
  struct curl_mem_buf *buf = userdata;
  size_t add = size * nmemb;
  char *new_data;
  size_t new_cap;

  if (add == 0)
    return 0;

  if (buf->len + add > LYRICS_MAX_HTTP_BYTES)
    return 0;

  if (buf->len + add + 1 > buf->cap)
    {
      new_cap = buf->cap ? buf->cap * 2 : 4096;
      while (new_cap < buf->len + add + 1)
	new_cap *= 2;
      if (new_cap > LYRICS_MAX_HTTP_BYTES + 1)
	new_cap = LYRICS_MAX_HTTP_BYTES + 1;
      new_data = realloc(buf->data, new_cap);
      if (!new_data)
	return 0;
      buf->data = new_data;
      buf->cap = new_cap;
    }

  memcpy(buf->data + buf->len, ptr, add);
  buf->len += add;
  buf->data[buf->len] = '\0';
  return add;
}

static char *
base64_encode(const unsigned char *src, size_t len)
{
  static const char tbl[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t out_len;
  char *out;
  size_t i = 0;
  size_t j = 0;

  if (!src || len == 0)
    return NULL;

  out_len = 4 * ((len + 2) / 3);
  out = malloc(out_len + 1);
  if (!out)
    return NULL;

  while (i < len)
    {
      uint32_t a = i < len ? src[i++] : 0;
      uint32_t b = i < len ? src[i++] : 0;
      uint32_t c = i < len ? src[i++] : 0;
      uint32_t triple = (a << 16) | (b << 8) | c;

      out[j++] = tbl[(triple >> 18) & 0x3F];
      out[j++] = tbl[(triple >> 12) & 0x3F];
      out[j++] = tbl[(triple >> 6) & 0x3F];
      out[j++] = tbl[triple & 0x3F];
    }

  if (len % 3 == 1)
    {
      out[out_len - 1] = '=';
      out[out_len - 2] = '=';
    }
  else if (len % 3 == 2)
    {
      out[out_len - 1] = '=';
    }

  out[out_len] = '\0';
  return out;
}

static bool
is_valid_utf8(const unsigned char *buf, size_t len, size_t *bom_skip)
{
  size_t i = 0;

  if (bom_skip)
    *bom_skip = 0;

  if (!buf || len == 0)
    return false;

  if (len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF)
    {
      i = 3;
      if (bom_skip)
	*bom_skip = 3;
    }

  while (i < len)
    {
      unsigned char c = buf[i];
      if (c == 0x00)
	return false;
      if (c <= 0x7F)
	{
	  i++;
	}
      else if (c >= 0xC2 && c <= 0xDF)
	{
	  if (i + 1 >= len || (buf[i + 1] & 0xC0) != 0x80)
	    return false;
	  i += 2;
	}
      else if (c >= 0xE0 && c <= 0xEF)
	{
	  if (i + 2 >= len)
	    return false;
	  if ((buf[i + 1] & 0xC0) != 0x80 || (buf[i + 2] & 0xC0) != 0x80)
	    return false;
	  if (c == 0xE0 && buf[i + 1] < 0xA0)
	    return false;
	  if (c == 0xED && buf[i + 1] > 0x9F)
	    return false;
	  i += 3;
	}
      else if (c >= 0xF0 && c <= 0xF4)
	{
	  if (i + 3 >= len)
	    return false;
	  if ((buf[i + 1] & 0xC0) != 0x80 || (buf[i + 2] & 0xC0) != 0x80 || (buf[i + 3] & 0xC0) != 0x80)
	    return false;
	  if (c == 0xF0 && buf[i + 1] < 0x90)
	    return false;
	  if (c == 0xF4 && buf[i + 1] > 0x8F)
	    return false;
	  i += 4;
	}
      else
	{
	  return false;
	}
    }

  return true;
}

static int
read_file_bytes(const char *path, unsigned char **out_buf, size_t *out_len)
{
  FILE *fp;
  struct stat st;
  unsigned char *buf;
  size_t n;

  *out_buf = NULL;
  *out_len = 0;

  if (!path || stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0)
    return -1;

  if (st.st_size > LYRICS_MAX_FILE_BYTES)
    {
      DPRINTF(E_WARN, L_WEB, "Lyrics file '%s' exceeds size limit (%lld bytes)\n",
              path, (long long)st.st_size);
      return -1;
    }

  fp = fopen(path, "rb");
  if (!fp)
    return -1;

  buf = malloc((size_t)st.st_size + 1);
  if (!buf)
    {
      fclose(fp);
      return -1;
    }

  n = fread(buf, 1, (size_t)st.st_size, fp);
  fclose(fp);

  if (n == 0)
    {
      free(buf);
      return -1;
    }

  buf[n] = '\0';
  *out_buf = buf;
  *out_len = n;
  return 0;
}

static int
populate_from_bytes(struct lyrics_result *out,
                    const char *source,
                    const char *matched_path,
                    const unsigned char *bytes,
                    size_t len)
{
  size_t bom_skip = 0;

  out->source = strdup(source);
  out->matched_path = matched_path ? strdup(matched_path) : NULL;
  out->lyrics_base64 = base64_encode(bytes, len);

  if (is_valid_utf8(bytes, len, &bom_skip))
    {
      size_t utf8_len = len - bom_skip;
      out->lyrics_utf8 = malloc(utf8_len + 1);
      if (out->lyrics_utf8)
	{
	  memcpy(out->lyrics_utf8, bytes + bom_skip, utf8_len);
	  out->lyrics_utf8[utf8_len] = '\0';
	}
    }

  return 0;
}

static int
get_lyrics_cache_dir(char *buf, size_t len)
{
  const char *db_path = NULL;
  char *copy;
  char *dir;

  if (cfg)
    {
      cfg_t *general = cfg_getsec(cfg, "general");
      if (general)
	{
	  db_path = cfg_getstr(general, "cache_path");
	  if (!db_path)
	    db_path = cfg_getstr(general, "db_path");
	}
    }

  if (db_path && db_path[0])
    {
      copy = strdup(db_path);
      if (copy)
	{
	  dir = dirname(copy);
	  snprintf(buf, len, "%s/lyrics", dir);
	  free(copy);
	  return 0;
	}
    }

  snprintf(buf, len, "%s", LYRICS_DEFAULT_CACHE_DIR);
  return 0;
}

static int
ensure_dir_exists(const char *path)
{
  struct stat st;
  char tmp[PATH_MAX];
  char *p;

  if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
    return 0;

  snprintf(tmp, sizeof(tmp), "%s", path);
  for (p = tmp + 1; *p; p++)
    {
      if (*p == '/')
	{
	  *p = '\0';
	  mkdir(tmp, 0777);
	  *p = '/';
	}
    }

  if (mkdir(tmp, 0777) != 0 && errno != EEXIST)
    {
      DPRINTF(E_WARN, L_WEB, "Could not create lyrics cache dir '%s': %s\n", tmp, strerror(errno));
      return -1;
    }

  chmod(tmp, 0777);
  return 0;
}

static bool
has_lrc_ext(const char *name)
{
  size_t n = strlen(name);
  return (n > 4 && strcasecmp(name + n - 4, ".lrc") == 0);
}

static void
normalize_stem(const char *in, char *out, size_t out_len)
{
  size_t len;
  char tmp[PATH_MAX];
  char *end;
  size_t i;
  size_t j = 0;

  snprintf(tmp, sizeof(tmp), "%s", in ? in : "");
  len = strlen(tmp);

  /* Strip common audio quality / duplicate suffixes */
  static const char *const suffixes[] = {
    "_4824_mmm", "4824_mmm", "_hires", "_hi-res", "-hires",
    " (hires)", " [hires]", "_lossless", "_mmm", "_sq", "_hq", "_hr",
    "_h", "_l", "-1", " (1)"
  };
  bool trimmed = true;
  while (trimmed)
    {
      trimmed = false;
      while (len > 0 && isspace((unsigned char)tmp[len - 1]))
	tmp[--len] = '\0';
      if (len > 6 && strcmp(tmp + len - 3, "\xE3\x80\x91") == 0)
	{
	  char *open = NULL;
	  for (char *p = tmp; (p = strstr(p, "\xE3\x80\x90")) != NULL; p += 3)
	    open = p;
	  if (open && open > tmp)
	    {
	      *open = '\0';
	      len = strlen(tmp);
	      trimmed = true;
	      continue;
	    }
	}
      for (i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++)
	{
	  size_t slen = strlen(suffixes[i]);
	  if (len > slen && strcasecmp(tmp + len - slen, suffixes[i]) == 0)
	    {
	      len -= slen;
	      tmp[len] = '\0';
	      trimmed = true;
	      break;
	    }
	}
    }

  for (i = 0; tmp[i] && j + 1 < out_len; i++)
    {
      unsigned char c = (unsigned char)tmp[i];
      if (isspace(c) || c == '_' || c == '-' || c == '.' || c == ',')
	continue;
      out[j++] = (char)tolower(c);
    }
  end = out + j;
  *end = '\0';
}

static int
scan_lrc_dir(const char *scan_dir,
             const char *stem,
             const char *norm_stem,
             const char *norm_meta_full,
             const char *norm_title,
             char *matched_path,
             size_t matched_len)
{
  DIR *dp;
  struct dirent *de;
  int pass;

  dp = opendir(scan_dir);
  if (!dp)
    return -1;

  for (pass = 0; pass < 3; pass++)
    {
      rewinddir(dp);
      while ((de = readdir(dp)) != NULL)
	{
	  char entry_stem[PATH_MAX];
	  char norm_entry[PATH_MAX];
	  char *edot;

	  if (!has_lrc_ext(de->d_name))
	    continue;

	  snprintf(entry_stem, sizeof(entry_stem), "%s", de->d_name);
	  edot = strrchr(entry_stem, '.');
	  if (edot)
	    *edot = '\0';

	  if (pass == 0 && strcasecmp(entry_stem, stem) == 0)
	    {
	      snprintf(matched_path, matched_len, "%s/%s", scan_dir, de->d_name);
	      closedir(dp);
	      return 0;
	    }
	  else if (pass == 1)
	    {
	      normalize_stem(entry_stem, norm_entry, sizeof(norm_entry));
	      if (norm_entry[0] && strcmp(norm_entry, norm_stem) == 0)
		{
		  snprintf(matched_path, matched_len, "%s/%s", scan_dir, de->d_name);
		  closedir(dp);
		  return 0;
		}
	    }
	  else if (pass == 2)
	    {
	      normalize_stem(entry_stem, norm_entry, sizeof(norm_entry));
	      if ((norm_meta_full[0] && strcmp(norm_entry, norm_meta_full) == 0) ||
		  (norm_title[0] && strcmp(norm_entry, norm_title) == 0))
		{
		  snprintf(matched_path, matched_len, "%s/%s", scan_dir, de->d_name);
		  closedir(dp);
		  return 0;
		}
	    }
	}
    }

  closedir(dp);
  return -1;
}

static int
find_external_lrc(const char *media_path,
                  const char *title,
                  const char *artist,
                  char *matched_path,
                  size_t matched_len)
{
  char path_copy1[PATH_MAX];
  char path_copy2[PATH_MAX];
  char stem[PATH_MAX];
  char candidate[PATH_MAX];
  char norm_stem[PATH_MAX];
  char norm_meta_full[PATH_MAX];
  char norm_title[PATH_MAX];
  const char *dir;
  const char *base;
  char *dot;
  struct stat st;

  if (!media_path || !media_path[0])
    return -1;

  snprintf(path_copy1, sizeof(path_copy1), "%s", media_path);
  snprintf(path_copy2, sizeof(path_copy2), "%s", media_path);
  dir = dirname(path_copy1);
  base = basename(path_copy2);

  snprintf(stem, sizeof(stem), "%s", base);
  dot = strrchr(stem, '.');
  if (dot)
    *dot = '\0';

  /* Direct fast paths */
  static const char *const subdirs[] = { "", "/lyrics", "/lrc", "/Lyrics" };
  static const char *const exts[] = { ".lrc", ".LRC" };
  for (size_t s = 0; s < sizeof(subdirs) / sizeof(subdirs[0]); s++)
    {
      for (size_t e = 0; e < sizeof(exts) / sizeof(exts[0]); e++)
	{
	  snprintf(candidate, sizeof(candidate), "%s%s/%s%s", dir, subdirs[s], stem, exts[e]);
	  if (stat(candidate, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0)
	    {
	      snprintf(matched_path, matched_len, "%s", candidate);
	      return 0;
	    }
	}
    }

  /* Normalized fuzzy scan across audio dir and lrc subdirs */
  normalize_stem(stem, norm_stem, sizeof(norm_stem));
  if (artist && artist[0] && strcasecmp(artist, "Unknown artist") != 0 && title && title[0])
    {
      char combined[PATH_MAX];
      snprintf(combined, sizeof(combined), "%s - %s", artist, title);
      normalize_stem(combined, norm_meta_full, sizeof(norm_meta_full));
    }
  else
    {
      norm_meta_full[0] = '\0';
    }

  if (title && title[0])
    normalize_stem(title, norm_title, sizeof(norm_title));
  else
    norm_title[0] = '\0';

  for (size_t s = 0; s < sizeof(subdirs) / sizeof(subdirs[0]); s++)
    {
      snprintf(candidate, sizeof(candidate), "%s%s", dir, subdirs[s]);
      if (scan_lrc_dir(candidate, stem, norm_stem, norm_meta_full, norm_title, matched_path, matched_len) == 0)
	return 0;
    }

  return -1;
}

static int
curl_fetch(const char *url,
           const char *post_body,
           const char *referer,
           struct curl_mem_buf *out)
{
  CURL *curl;
  CURLcode res;
  struct curl_slist *headers = NULL;
  long code = 0;

  memset(out, 0, sizeof(*out));
  curl = curl_easy_init();
  if (!curl)
    return -1;

  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36");
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 2L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 4L);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_mem_write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, out);

  if (referer)
    {
      char ref_hdr[256];
      snprintf(ref_hdr, sizeof(ref_hdr), "Referer: %s", referer);
      headers = curl_slist_append(headers, ref_hdr);
    }

  if (post_body)
    {
      headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
      curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_body);
    }

  if (headers)
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  res = curl_easy_perform(curl);
  if (res == CURLE_OK)
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);

  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);

  if (res != CURLE_OK || code < 200 || code >= 300 || !out->data)
    {
      free(out->data);
      out->data = NULL;
      out->len = 0;
      return -1;
    }

  return 0;
}

static void
clean_search_term(const char *in, char *out, size_t out_len)
{
  static const char *const exts[] = {
    ".flac", ".m4a", ".m4b", ".mp4", ".aac", ".mp3", ".mp2",
    ".wav", ".ape", ".ogg", ".oga", ".opus", ".wma", ".aiff", ".aif", ".wv"
  };
  static const char *const suffixes[] = {
    "_4824_mmm", "4824_mmm", "_hires", "_hi-res", "-hires",
    "_lossless", "_mmm", "_sq", "_hq", "_hr", "_h", "_l"
  };
  size_t j = 0;
  bool in_paren = false;
  bool in_cn_bracket = false;
  char paren_close = 0;
  size_t len;

  if (!in || strcasecmp(in, "Unknown artist") == 0)
    {
      out[0] = '\0';
      return;
    }

  for (size_t i = 0; in[i] && j + 1 < out_len; i++)
    {
      unsigned char c = (unsigned char)in[i];
      if (!in_paren && !in_cn_bracket && (c == '(' || c == '['))
	{
	  in_paren = true;
	  paren_close = (c == '(') ? ')' : ']';
	  continue;
	}
      if (!in_paren && !in_cn_bracket && strncmp(in + i, "\xE3\x80\x90", 3) == 0)
	{
	  in_cn_bracket = true;
	  i += 2;
	  continue;
	}
      if (in_cn_bracket)
	{
	  if (strncmp(in + i, "\xE3\x80\x91", 3) == 0)
	    {
	      in_cn_bracket = false;
	      i += 2;
	    }
	  continue;
	}
      if (in_paren)
	{
	  if (c == (unsigned char)paren_close)
	    in_paren = false;
	  continue;
	}
      if (c == '/' || c == '\\' || c == '_')
	c = ' ';
      out[j++] = (char)c;
    }
  out[j] = '\0';

  len = strlen(out);
  while (len > 0 && isspace((unsigned char)out[len - 1]))
    out[--len] = '\0';
  for (size_t e = 0; e < sizeof(exts) / sizeof(exts[0]); e++)
    {
      size_t elen = strlen(exts[e]);
      if (len > elen && strcasecmp(out + len - elen, exts[e]) == 0)
	{
	  len -= elen;
	  out[len] = '\0';
	  break;
	}
    }
  for (size_t s = 0; s < sizeof(suffixes) / sizeof(suffixes[0]); s++)
    {
      size_t slen = strlen(suffixes[s]);
      if (len > slen && strcasecmp(out + len - slen, suffixes[s]) == 0)
	{
	  len -= slen;
	  out[len] = '\0';
	  break;
	}
    }
  while (len > 0 && (out[len - 1] == '.' || isspace((unsigned char)out[len - 1])))
    out[--len] = '\0';
}

static char *
fetch_netease_lyrics(const char *title, const char *artist, int length_ms)
{
  CURL *esc_curl;
  char clean_title[256];
  char clean_artist[256];
  char query[512];
  char *escaped;
  char post_body[1536];
  struct curl_mem_buf search_buf;
  struct curl_mem_buf lyric_buf;
  json_object *root = NULL;
  json_object *result = NULL;
  json_object *songs = NULL;
  int64_t best_id = 0;
  int best_score = INT_MIN;
  int n;
  char lyric_url[256];
  json_object *lroot = NULL;
  json_object *lrc_obj = NULL;
  json_object *tlrc_obj = NULL;
  json_object *val_obj = NULL;
  const char *main_lyric = NULL;
  const char *trans_lyric = NULL;
  char *combined = NULL;

  clean_search_term(title, clean_title, sizeof(clean_title));
  clean_search_term(artist, clean_artist, sizeof(clean_artist));

  if (!clean_title[0])
    return NULL;

  if (clean_artist[0])
    snprintf(query, sizeof(query), "%s %s", clean_artist, clean_title);
  else
    snprintf(query, sizeof(query), "%s", clean_title);

  esc_curl = curl_easy_init();
  if (!esc_curl)
    return NULL;
  escaped = curl_easy_escape(esc_curl, query, 0);
  curl_easy_cleanup(esc_curl);
  if (!escaped)
    return NULL;

  snprintf(post_body, sizeof(post_body), "s=%s&type=1&offset=0&limit=5", escaped);
  curl_free(escaped);

  if (curl_fetch("http://music.163.com/api/search/get", post_body, "http://music.163.com", &search_buf) < 0)
    return NULL;

  root = json_tokener_parse(search_buf.data);
  free(search_buf.data);
  if (!root)
    return NULL;

  if (!json_object_object_get_ex(root, "result", &result) ||
      !json_object_object_get_ex(result, "songs", &songs) ||
      !json_object_is_type(songs, json_type_array))
    {
      json_object_put(root);
      return NULL;
    }

  n = (int)json_object_array_length(songs);
  for (int i = 0; i < n; i++)
    {
      json_object *s = json_object_array_get_idx(songs, i);
      json_object *id_obj = NULL;
      json_object *dur_obj = NULL;
      json_object *name_obj = NULL;
      int64_t sid = 0;
      int dur = 0;
      int score = 0;

      if (!s || !json_object_object_get_ex(s, "id", &id_obj))
	continue;
      sid = json_object_get_int64(id_obj);
      if (sid <= 0)
	continue;

      if (json_object_object_get_ex(s, "duration", &dur_obj))
	dur = json_object_get_int(dur_obj);

      if (length_ms > 0 && dur > 0)
	{
	  int diff = abs(dur - length_ms);
	  if (diff <= 3000)
	    score += 50;
	  else if (diff <= 8000)
	    score += 25;
	  else if (diff > 20000)
	    score -= 30;
	}

      if (json_object_object_get_ex(s, "name", &name_obj))
	{
	  const char *sname = json_object_get_string(name_obj);
	  if (sname && strcasestr(sname, clean_title))
	    score += 20;
	}

      score -= i * 2;
      if (score > best_score)
	{
	  best_score = score;
	  best_id = sid;
	}
    }

  json_object_put(root);
  if (best_id <= 0)
    return NULL;

  snprintf(lyric_url, sizeof(lyric_url),
           "http://music.163.com/api/song/lyric?os=pc&id=%" PRId64 "&lv=-1&tv=-1",
           best_id);

  if (curl_fetch(lyric_url, NULL, "http://music.163.com", &lyric_buf) < 0)
    return NULL;

  lroot = json_tokener_parse(lyric_buf.data);
  free(lyric_buf.data);
  if (!lroot)
    return NULL;

  if (json_object_object_get_ex(lroot, "lrc", &lrc_obj) &&
      json_object_object_get_ex(lrc_obj, "lyric", &val_obj))
    main_lyric = json_object_get_string(val_obj);

  if (json_object_object_get_ex(lroot, "tlyric", &tlrc_obj) &&
      json_object_object_get_ex(tlrc_obj, "lyric", &val_obj))
    trans_lyric = json_object_get_string(val_obj);

  if (main_lyric && main_lyric[0])
    {
      if (trans_lyric && trans_lyric[0] && strchr(trans_lyric, '['))
	{
	  size_t mlen = strlen(main_lyric);
	  size_t tlen = strlen(trans_lyric);
	  combined = malloc(mlen + tlen + 2);
	  if (combined)
	    snprintf(combined, mlen + tlen + 2, "%s\n%s", main_lyric, trans_lyric);
	}
      else
	{
	  combined = strdup(main_lyric);
	}
    }

  json_object_put(lroot);
  return combined;
}

static char *
fetch_lrclib_lyrics(const char *title, const char *artist, int length_ms)
{
  CURL *esc_curl;
  char clean_title[256];
  char clean_artist[256];
  char query[512];
  char *escaped;
  char url[1536];
  struct curl_mem_buf resp;
  json_object *arr = NULL;
  int n;
  const char *best_text = NULL;
  int best_score = INT_MIN;
  char *result = NULL;

  clean_search_term(title, clean_title, sizeof(clean_title));
  clean_search_term(artist, clean_artist, sizeof(clean_artist));

  if (!clean_title[0])
    return NULL;

  if (clean_artist[0])
    snprintf(query, sizeof(query), "%s %s", clean_artist, clean_title);
  else
    snprintf(query, sizeof(query), "%s", clean_title);

  esc_curl = curl_easy_init();
  if (!esc_curl)
    return NULL;
  escaped = curl_easy_escape(esc_curl, query, 0);
  curl_easy_cleanup(esc_curl);
  if (!escaped)
    return NULL;

  snprintf(url, sizeof(url), "https://lrclib.net/api/search?q=%s", escaped);
  curl_free(escaped);

  if (curl_fetch(url, NULL, NULL, &resp) < 0)
    return NULL;

  arr = json_tokener_parse(resp.data);
  free(resp.data);
  if (!arr || !json_object_is_type(arr, json_type_array))
    {
      if (arr)
	json_object_put(arr);
      return NULL;
    }

  n = (int)json_object_array_length(arr);
  for (int i = 0; i < n; i++)
    {
      json_object *item = json_object_array_get_idx(arr, i);
      json_object *synced_obj = NULL;
      json_object *plain_obj = NULL;
      json_object *dur_obj = NULL;
      const char *synced = NULL;
      const char *plain = NULL;
      const char *cand = NULL;
      int score = 0;

      if (!item)
	continue;

      if (json_object_object_get_ex(item, "syncedLyrics", &synced_obj) &&
	  json_object_is_type(synced_obj, json_type_string))
	synced = json_object_get_string(synced_obj);

      if (json_object_object_get_ex(item, "plainLyrics", &plain_obj) &&
	  json_object_is_type(plain_obj, json_type_string))
	plain = json_object_get_string(plain_obj);

      if (synced && synced[0])
	{
	  cand = synced;
	  score += 40;
	}
      else if (plain && plain[0])
	{
	  cand = plain;
	}
      else
	{
	  continue;
	}

      if (length_ms > 0 && json_object_object_get_ex(item, "duration", &dur_obj))
	{
	  int dur_ms = (int)(json_object_get_double(dur_obj) * 1000.0);
	  if (dur_ms > 0)
	    {
	      int diff = abs(dur_ms - length_ms);
	      if (diff <= 5000)
		score += 40;
	      else if (diff <= 10000)
		score += 15;
	      else if (diff > 25000)
		score -= 30;
	    }
	}

      score -= i;
      if (score > best_score)
	{
	  best_score = score;
	  best_text = cand;
	}
    }

  if (best_text && best_text[0])
    result = strdup(best_text);

  json_object_put(arr);
  return result;
}

static int
write_text_file(const char *path, const char *content)
{
  FILE *fp;
  size_t len = strlen(content);
  size_t written;

  fp = fopen(path, "wb");
  if (!fp)
    return -1;

  written = fwrite(content, 1, len, fp);
  fclose(fp);
  if (written != len)
    return -1;

  chmod(path, 0666);
  return 0;
}

void
lyrics_result_free(struct lyrics_result *res)
{
  if (!res)
    return;
  free(res->source);
  free(res->lyrics_base64);
  free(res->lyrics_utf8);
  free(res->matched_path);
  memset(res, 0, sizeof(*res));
}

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
               struct lyrics_result *out)
{
  char cache_dir[PATH_MAX];
  char custom_path[PATH_MAX];
  char auto_path[PATH_MAX];
  char ext_path[PATH_MAX];
  unsigned char *bytes = NULL;
  size_t len = 0;

  (void)album;
  memset(out, 0, sizeof(*out));

  get_lyrics_cache_dir(cache_dir, sizeof(cache_dir));

  /* 1. User custom lyrics */
  if (track_id > 0)
    {
      snprintf(custom_path, sizeof(custom_path), "%s/custom_%d.lrc", cache_dir, track_id);
      if (read_file_bytes(custom_path, &bytes, &len) == 0 && len > 0)
	{
	  populate_from_bytes(out, "custom", custom_path, bytes, len);
	  free(bytes);
	  return 0;
	}
      free(bytes);
      bytes = NULL;
      len = 0;
    }

  /* 2. External .lrc file alongside audio file */
  if (data_kind == DATA_KIND_FILE && media_path && media_path[0])
    {
      if (find_external_lrc(media_path, title, artist, ext_path, sizeof(ext_path)) == 0 &&
	  read_file_bytes(ext_path, &bytes, &len) == 0 && len > 0)
	{
	  populate_from_bytes(out, "lrc", ext_path, bytes, len);
	  free(bytes);
	  return 0;
	}
      free(bytes);
      bytes = NULL;
      len = 0;
    }

  /* 3. Embedded audio tag lyrics */
  if (embedded_lyrics && embedded_lyrics[0])
    {
      populate_from_bytes(out, "embedded", NULL,
                          (const unsigned char *)embedded_lyrics,
                          strlen(embedded_lyrics));
      return 0;
    }

  /* 4. Cached online lyrics */
  if (track_id > 0)
    {
      snprintf(auto_path, sizeof(auto_path), "%s/auto_%d.lrc", cache_dir, track_id);
      if (read_file_bytes(auto_path, &bytes, &len) == 0 && len > 0)
	{
	  populate_from_bytes(out, "cached", auto_path, bytes, len);
	  free(bytes);
	  return 0;
	}
      free(bytes);
      bytes = NULL;
      len = 0;
    }

  /* 5. Online lyrics search (NetEase -> LRCLIB) */
  if (allow_online && title && title[0])
    {
      const char *safe_artist = (artist && strcasecmp(artist, "Unknown artist") != 0) ? artist : NULL;
      char *online = fetch_netease_lyrics(title, safe_artist, length_ms);
      if (!online)
	online = fetch_lrclib_lyrics(title, safe_artist, length_ms);

      if (online && online[0])
	{
	  const char *saved_path = NULL;
	  if (track_id > 0 && ensure_dir_exists(cache_dir) == 0)
	    {
	      if (write_text_file(auto_path, online) == 0)
		saved_path = auto_path;
	    }
	  populate_from_bytes(out, "online", saved_path,
	                      (const unsigned char *)online,
	                      strlen(online));
	  free(online);
	  return 0;
	}
      free(online);
    }

  out->source = strdup("none");
  return 0;
}

int
lyrics_save_custom(int track_id, const char *content)
{
  char cache_dir[PATH_MAX];
  char custom_path[PATH_MAX];
  char auto_path[PATH_MAX];

  if (track_id <= 0)
    return -1;

  get_lyrics_cache_dir(cache_dir, sizeof(cache_dir));
  snprintf(custom_path, sizeof(custom_path), "%s/custom_%d.lrc", cache_dir, track_id);
  snprintf(auto_path, sizeof(auto_path), "%s/auto_%d.lrc", cache_dir, track_id);

  if (!content || content[0] == '\0')
    {
      unlink(custom_path);
      unlink(auto_path);
      return 0;
    }

  if (ensure_dir_exists(cache_dir) < 0)
    return -1;

  return write_text_file(custom_path, content);
}
