/*
 * Custom Songlists persistence & resolution helper for OwnTone-Pro
 */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "db.h"
#include "library.h"
#include "logger.h"
#include "misc.h"
#include "misc_json.h"
#include "songlists_helper.h"

#define SONGLISTS_PRIMARY_PATH   "/var/cache/owntone/songlists.json"
#define SONGLISTS_FALLBACK_PATH  CONFDIR "/songlists.json"
#define SONGLISTS_MAX_FILE_BYTES (8 * 1024 * 1024)
#define SONGLISTS_MAX_NAME_LEN   128
#define SONGLISTS_MAX_DESC_LEN   512

static pthread_mutex_t songlists_lock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t songlist_seq = 0;

static bool
is_valid_id(const char *id)
{
  size_t i;
  size_t len;

  if (!id)
    return false;

  len = strlen(id);
  if (len == 0 || len > 64)
    return false;

  for (i = 0; i < len; i++)
    {
      unsigned char c = (unsigned char)id[i];
      if (!isalnum(c) && c != '_' && c != '-')
        return false;
    }

  return true;
}

static char *
trim_copy(const char *src, size_t max_len)
{
  const char *start;
  const char *end;
  size_t len;
  char *out;

  if (!src)
    return NULL;

  start = src;
  while (*start && isspace((unsigned char)*start))
    start++;

  end = start + strlen(start);
  while (end > start && isspace((unsigned char)*(end - 1)))
    end--;

  len = (size_t)(end - start);
  if (len > max_len)
    len = max_len;

  out = malloc(len + 1);
  if (!out)
    return NULL;

  memcpy(out, start, len);
  out[len] = '\0';
  return out;
}

static const char *
resolve_store_path(char *buf, size_t buf_sz)
{
  snprintf(buf, buf_sz, "%s", SONGLISTS_PRIMARY_PATH);
  return buf;
}

static json_object *
create_empty_store(void)
{
  json_object *root = json_object_new_object();
  json_object_object_add(root, "version", json_object_new_int(1));
  json_object_object_add(root, "items", json_object_new_array());
  return root;
}

static json_object *
load_store_locked(char *path_buf, size_t buf_sz)
{
  const char *path = resolve_store_path(path_buf, buf_sz);
  struct stat st;
  FILE *fp;
  char *raw;
  size_t n;
  json_object *root;
  json_object *items;

  if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0)
    return create_empty_store();

  if (st.st_size > SONGLISTS_MAX_FILE_BYTES)
    {
      DPRINTF(E_LOG, L_WEB, "Songlists file '%s' exceeds size limit\n", path);
      return create_empty_store();
    }

  fp = fopen(path, "rb");
  if (!fp)
    return create_empty_store();

  raw = malloc((size_t)st.st_size + 1);
  if (!raw)
    {
      fclose(fp);
      return create_empty_store();
    }

  n = fread(raw, 1, (size_t)st.st_size, fp);
  fclose(fp);
  raw[n] = '\0';

  root = json_tokener_parse(raw);
  free(raw);

  if (!root || !json_object_is_type(root, json_type_object)
      || !json_object_object_get_ex(root, "items", &items)
      || !json_object_is_type(items, json_type_array))
    {
      jparse_free(root);
      return create_empty_store();
    }

  return root;
}

static int
save_store_locked(const char *path, json_object *root)
{
  char tmp_path[PATH_MAX];
  const char *serialized;
  FILE *fp;
  size_t len;
  int ret;

  ret = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
  if (ret < 0 || (size_t)ret >= sizeof(tmp_path))
    return -1;

  serialized = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PRETTY);
  if (!serialized)
    return -1;

  fp = fopen(tmp_path, "wb");
  if (!fp)
    {
      DPRINTF(E_LOG, L_WEB, "Failed to open '%s' for writing: %s\n", tmp_path, strerror(errno));
      return -1;
    }

  len = strlen(serialized);
  if (fwrite(serialized, 1, len, fp) != len || fwrite("\n", 1, 1, fp) != 1)
    {
      fclose(fp);
      unlink(tmp_path);
      return -1;
    }

  fflush(fp);
  fsync(fileno(fp));
  fclose(fp);

  chmod(tmp_path, 0666);

  if (rename(tmp_path, path) != 0)
    {
      DPRINTF(E_LOG, L_WEB, "Failed to rename '%s' -> '%s': %s\n", tmp_path, path, strerror(errno));
      unlink(tmp_path);
      return -1;
    }

  return 0;
}

static json_object *
find_songlist_by_id(json_object *root, const char *id, size_t *out_idx)
{
  json_object *items = NULL;
  size_t i;
  size_t len;

  if (!json_object_object_get_ex(root, "items", &items) || !json_object_is_type(items, json_type_array))
    return NULL;

  len = json_object_array_length(items);
  for (i = 0; i < len; i++)
    {
      json_object *entry = json_object_array_get_idx(items, i);
      const char *entry_id = jparse_str_from_obj(entry, "id");
      if (entry_id && strcmp(entry_id, id) == 0)
        {
          if (out_idx)
            *out_idx = i;
          return entry;
        }
    }

  return NULL;
}

static bool
array_contains_string(json_object *arr, const char *val)
{
  size_t i;
  size_t len;

  if (!arr || !val)
    return false;

  len = json_object_array_length(arr);
  for (i = 0; i < len; i++)
    {
      json_object *item = json_object_array_get_idx(arr, i);
      const char *s = json_object_get_string(item);
      if (s && strcmp(s, val) == 0)
        return true;
    }

  return false;
}

static void
safe_add_str(json_object *obj, const char *key, const char *val)
{
  if (val)
    json_object_object_add(obj, key, json_object_new_string(val));
}

static json_object *
mfi_to_track_json(struct media_file_info *mfi)
{
  json_object *obj = json_object_new_object();
  char uri[128];
  char artwork_url[128];

  json_object_object_add(obj, "id", json_object_new_int64((int64_t)mfi->id));
  safe_add_str(obj, "title", mfi->title);
  safe_add_str(obj, "artist", mfi->artist);
  safe_add_str(obj, "album", mfi->album);
  safe_add_str(obj, "album_artist", mfi->album_artist);
  safe_add_str(obj, "composer", mfi->composer);
  safe_add_str(obj, "genre", mfi->genre);
  safe_add_str(obj, "comment", mfi->comment);
  json_object_object_add(obj, "year", json_object_new_int64((int64_t)mfi->year));
  json_object_object_add(obj, "track_number", json_object_new_int64((int64_t)mfi->track));
  json_object_object_add(obj, "disc_number", json_object_new_int64((int64_t)mfi->disc));
  json_object_object_add(obj, "length_ms", json_object_new_int64((int64_t)mfi->song_length));
  json_object_object_add(obj, "play_count", json_object_new_int64((int64_t)mfi->play_count));
  safe_add_str(obj, "type", mfi->type);
  json_object_object_add(obj, "samplerate", json_object_new_int64((int64_t)mfi->samplerate));
  json_object_object_add(obj, "bitrate", json_object_new_int64((int64_t)mfi->bitrate));
  json_object_object_add(obj, "channels", json_object_new_int64((int64_t)mfi->channels));
  safe_add_str(obj, "media_kind", db_media_kind_label(mfi->media_kind));
  safe_add_str(obj, "data_kind", db_data_kind_label(mfi->data_kind));
  safe_add_str(obj, "path", mfi->path);

  snprintf(uri, sizeof(uri), "library:track:%" PRIu32, mfi->id);
  json_object_object_add(obj, "uri", json_object_new_string(uri));

  snprintf(artwork_url, sizeof(artwork_url), "/artwork/item/%" PRIu32, mfi->id);
  json_object_object_add(obj, "artwork_url", json_object_new_string(artwork_url));

  return obj;
}

static json_object *
songlist_summary_from_entry(json_object *entry, bool resolve_cover)
{
  json_object *out = json_object_new_object();
  json_object *paths = NULL;
  const char *id = jparse_str_from_obj(entry, "id");
  const char *name = jparse_str_from_obj(entry, "name");
  const char *desc = jparse_str_from_obj(entry, "description");
  char uri[128];
  char artwork_url[128];
  int valid_count = 0;
  int first_file_id = 0;

  safe_add_str(out, "id", id);
  safe_add_str(out, "name", name ? name : "");
  safe_add_str(out, "description", desc ? desc : "");
  json_object_object_add(out, "created_at", json_object_new_int64(jparse_int_from_obj(entry, "created_at")));
  json_object_object_add(out, "updated_at", json_object_new_int64(jparse_int_from_obj(entry, "updated_at")));

  if (id)
    {
      snprintf(uri, sizeof(uri), "library:songlist:%s", id);
      json_object_object_add(out, "uri", json_object_new_string(uri));
    }

  if (json_object_object_get_ex(entry, "paths", &paths) && json_object_is_type(paths, json_type_array))
    {
      size_t len = json_object_array_length(paths);
      if (!resolve_cover)
        {
          valid_count = (int)len;
        }
      else
        {
          size_t i;
          for (i = 0; i < len; i++)
            {
              const char *p = json_object_get_string(json_object_array_get_idx(paths, i));
              int fid = p ? db_file_id_bypath(p) : 0;
              if (fid > 0)
                {
                  if (first_file_id == 0)
                    first_file_id = fid;
                  valid_count++;
                }
            }
        }
    }

  json_object_object_add(out, "track_count", json_object_new_int(valid_count));
  if (first_file_id > 0)
    {
      snprintf(artwork_url, sizeof(artwork_url), "/artwork/item/%d", first_file_id);
      json_object_object_add(out, "artwork_url", json_object_new_string(artwork_url));
    }

  return out;
}

static char **
snapshot_paths_copy(json_object *entry, size_t *out_len)
{
  json_object *paths = NULL;
  size_t len;
  char **arr;
  size_t i;

  *out_len = 0;
  if (!entry || !json_object_object_get_ex(entry, "paths", &paths) || !json_object_is_type(paths, json_type_array))
    return NULL;

  len = json_object_array_length(paths);
  if (len == 0)
    return NULL;

  arr = calloc(len, sizeof(char *));
  if (!arr)
    return NULL;

  for (i = 0; i < len; i++)
    {
      const char *p = json_object_get_string(json_object_array_get_idx(paths, i));
      arr[i] = p ? strdup(p) : NULL;
    }

  *out_len = len;
  return arr;
}

static void
free_paths_copy(char **arr, size_t len)
{
  size_t i;

  if (!arr)
    return;

  for (i = 0; i < len; i++)
    free(arr[i]);
  free(arr);
}

json_object *
songlists_list_json(void)
{
  char path_buf[PATH_MAX];
  json_object *root;
  json_object *src_items = NULL;
  json_object *reply;
  json_object *out_items;
  size_t i;
  size_t len = 0;

  reply = json_object_new_object();
  out_items = json_object_new_array();
  json_object_object_add(reply, "items", out_items);

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  if (json_object_object_get_ex(root, "items", &src_items) && json_object_is_type(src_items, json_type_array))
    {
      len = json_object_array_length(src_items);
      for (i = 0; i < len; i++)
        {
          json_object *entry = json_object_array_get_idx(src_items, i);
          json_object_array_add(out_items, songlist_summary_from_entry(entry, true));
        }
    }
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);

  json_object_object_add(reply, "total", json_object_new_int((int)len));
  return reply;
}

json_object *
songlists_get_json(const char *id, bool *notfound)
{
  char path_buf[PATH_MAX];
  json_object *root;
  json_object *entry;
  json_object *out = NULL;
  char **paths = NULL;
  size_t paths_len = 0;
  json_object *tracks_obj;
  json_object *track_items;
  int valid_count = 0;
  int first_file_id = 0;
  size_t i;

  if (notfound)
    *notfound = true;

  if (!is_valid_id(id))
    return NULL;

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  entry = find_songlist_by_id(root, id, NULL);
  if (entry)
    {
      if (notfound)
        *notfound = false;
      out = songlist_summary_from_entry(entry, false);
      paths = snapshot_paths_copy(entry, &paths_len);
    }
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);

  if (!out)
    return NULL;

  tracks_obj = json_object_new_object();
  track_items = json_object_new_array();
  json_object_object_add(tracks_obj, "items", track_items);

  for (i = 0; i < paths_len; i++)
    {
      int fid;
      struct media_file_info *mfi;

      if (!paths[i])
        continue;

      fid = db_file_id_bypath(paths[i]);
      if (fid <= 0)
        continue;

      mfi = db_file_fetch_byid(fid);
      if (!mfi)
        continue;

      if (first_file_id == 0)
        first_file_id = fid;

      json_object_array_add(track_items, mfi_to_track_json(mfi));
      valid_count++;
      free_mfi(mfi, 0);
    }

  free_paths_copy(paths, paths_len);

  json_object_object_add(tracks_obj, "total", json_object_new_int(valid_count));
  json_object_object_add(out, "track_count", json_object_new_int(valid_count));
  if (first_file_id > 0)
    {
      char artwork_url[128];
      snprintf(artwork_url, sizeof(artwork_url), "/artwork/item/%d", first_file_id);
      json_object_object_add(out, "artwork_url", json_object_new_string(artwork_url));
    }
  json_object_object_add(out, "tracks", tracks_obj);
  return out;
}

json_object *
songlists_create(const char *name, const char *description)
{
  char path_buf[PATH_MAX];
  char *trimmed_name;
  char *trimmed_desc;
  char new_id[64];
  int64_t now;
  json_object *root;
  json_object *items = NULL;
  json_object *entry;
  json_object *summary = NULL;

  trimmed_name = trim_copy(name, SONGLISTS_MAX_NAME_LEN);
  if (!trimmed_name || strlen(trimmed_name) == 0)
    {
      free(trimmed_name);
      return NULL;
    }

  trimmed_desc = trim_copy(description ? description : "", SONGLISTS_MAX_DESC_LEN);
  now = (int64_t)time(NULL);

  pthread_mutex_lock(&songlists_lock);
  songlist_seq++;
  snprintf(new_id, sizeof(new_id), "sl_%" PRIx64 "_%u", (uint64_t)now, songlist_seq);

  root = load_store_locked(path_buf, sizeof(path_buf));
  if (!json_object_object_get_ex(root, "items", &items) || !json_object_is_type(items, json_type_array))
    {
      items = json_object_new_array();
      json_object_object_add(root, "items", items);
    }

  entry = json_object_new_object();
  json_object_object_add(entry, "id", json_object_new_string(new_id));
  json_object_object_add(entry, "name", json_object_new_string(trimmed_name));
  json_object_object_add(entry, "description", json_object_new_string(trimmed_desc ? trimmed_desc : ""));
  json_object_object_add(entry, "created_at", json_object_new_int64(now));
  json_object_object_add(entry, "updated_at", json_object_new_int64(now));
  json_object_object_add(entry, "paths", json_object_new_array());
  json_object_array_add(items, entry);

  if (save_store_locked(path_buf, root) == 0)
    summary = songlist_summary_from_entry(entry, false);

  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);

  free(trimmed_name);
  free(trimmed_desc);
  return summary;
}

int
songlists_update(const char *id, const char *name, const char *description, json_object *paths_array, bool *notfound)
{
  char path_buf[PATH_MAX];
  json_object *root;
  json_object *entry;
  char *trimmed_name = NULL;
  char *trimmed_desc = NULL;
  int ret = -1;

  if (notfound)
    *notfound = false;

  if (!is_valid_id(id))
    return -1;

  if (name)
    {
      trimmed_name = trim_copy(name, SONGLISTS_MAX_NAME_LEN);
      if (!trimmed_name || strlen(trimmed_name) == 0)
        {
          free(trimmed_name);
          return -1;
        }
    }

  if (description)
    trimmed_desc = trim_copy(description, SONGLISTS_MAX_DESC_LEN);

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  entry = find_songlist_by_id(root, id, NULL);
  if (!entry)
    {
      if (notfound)
        *notfound = true;
      goto out;
    }

  if (trimmed_name)
    json_object_object_add(entry, "name", json_object_new_string(trimmed_name));

  if (trimmed_desc)
    json_object_object_add(entry, "description", json_object_new_string(trimmed_desc));

  if (paths_array && json_object_is_type(paths_array, json_type_array))
    {
      json_object *dedup = json_object_new_array();
      size_t i;
      size_t len = json_object_array_length(paths_array);
      for (i = 0; i < len; i++)
        {
          const char *p = json_object_get_string(json_object_array_get_idx(paths_array, i));
          if (p && strlen(p) > 0 && !array_contains_string(dedup, p))
            json_object_array_add(dedup, json_object_new_string(p));
        }
      json_object_object_add(entry, "paths", dedup);
    }

  json_object_object_add(entry, "updated_at", json_object_new_int64((int64_t)time(NULL)));
  ret = save_store_locked(path_buf, root);

 out:
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);
  free(trimmed_name);
  free(trimmed_desc);
  return ret;
}

int
songlists_delete(const char *id, bool *notfound)
{
  char path_buf[PATH_MAX];
  json_object *root;
  json_object *items = NULL;
  size_t idx = 0;
  int ret = -1;

  if (notfound)
    *notfound = false;

  if (!is_valid_id(id))
    return -1;

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  if (!find_songlist_by_id(root, id, &idx)
      || !json_object_object_get_ex(root, "items", &items))
    {
      if (notfound)
        *notfound = true;
      goto out;
    }

  json_object_array_del_idx(items, idx, 1);
  ret = save_store_locked(path_buf, root);

 out:
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);
  return ret;
}

static void
collect_path_append(char ***list, size_t *len, size_t *cap, const char *path)
{
  char **new_list;
  size_t new_cap;

  if (!path || strlen(path) == 0)
    return;

  if (*len == *cap)
    {
      new_cap = (*cap == 0) ? 16 : (*cap * 2);
      new_list = realloc(*list, new_cap * sizeof(char *));
      if (!new_list)
        return;
      *list = new_list;
      *cap = new_cap;
    }

  (*list)[*len] = strdup(path);
  if ((*list)[*len])
    (*len)++;
}

static void
collect_from_directory(const char *dir_raw, char ***list, size_t *len, size_t *cap)
{
  struct query_params qp;
  struct db_media_file_info dbmfi;
  char *dir_clean;
  size_t dlen;

  if (!dir_raw || strlen(dir_raw) == 0)
    return;

  dir_clean = strdup(dir_raw);
  if (!dir_clean)
    return;

  dlen = strlen(dir_clean);
  while (dlen > 1 && dir_clean[dlen - 1] == '/')
    dir_clean[--dlen] = '\0';

  memset(&qp, 0, sizeof(qp));
  qp.type = Q_ITEMS;
  qp.sort = S_VPATH;
  if (strcmp(dir_clean, "/") == 0)
    qp.filter = db_mprintf("(f.path LIKE '/%%')");
  else
    qp.filter = db_mprintf("(f.path LIKE '%q/%%')", dir_clean);
  free(dir_clean);

  if (!qp.filter)
    return;

  if (db_query_start(&qp) == 0)
    {
      while (db_query_fetch_file(&dbmfi, &qp) == 0 && dbmfi.id)
        {
          if (dbmfi.path)
            collect_path_append(list, len, cap, dbmfi.path);
        }
    }
  db_query_end(&qp);
  free(qp.filter);
}

static void
collect_from_queue(char ***list, size_t *len, size_t *cap)
{
  struct query_params qp;
  struct db_queue_item qi;

  memset(&qp, 0, sizeof(qp));
  if (db_queue_enum_start(&qp) < 0)
    return;

  while (db_queue_enum_fetch(&qp, &qi) == 0 && qi.id > 0)
    {
      if (qi.data_kind == DATA_KIND_FILE && qi.path)
        collect_path_append(list, len, cap, qi.path);
    }

  db_queue_enum_end(&qp);
}

static void
collect_candidate_paths(json_object *req_body, char ***out_list, size_t *out_len)
{
  char **list = NULL;
  size_t len = 0;
  size_t cap = 0;
  json_object *arr = NULL;
  const char *dir_str;

  if (!req_body)
    {
      *out_list = NULL;
      *out_len = 0;
      return;
    }

  if (json_object_object_get_ex(req_body, "track_ids", &arr) && json_object_is_type(arr, json_type_array))
    {
      size_t i;
      size_t n = json_object_array_length(arr);
      for (i = 0; i < n; i++)
        {
          int tid = json_object_get_int(json_object_array_get_idx(arr, i));
          if (tid > 0)
            {
              char *p = db_file_path_byid(tid);
              if (p)
                {
                  collect_path_append(&list, &len, &cap, p);
                  free(p);
                }
            }
        }
    }

  if (json_object_object_get_ex(req_body, "paths", &arr) && json_object_is_type(arr, json_type_array))
    {
      size_t i;
      size_t n = json_object_array_length(arr);
      for (i = 0; i < n; i++)
        {
          const char *p = json_object_get_string(json_object_array_get_idx(arr, i));
          if (p && db_file_id_bypath(p) > 0)
            collect_path_append(&list, &len, &cap, p);
        }
    }

  dir_str = jparse_str_from_obj(req_body, "directory");
  if (dir_str)
    collect_from_directory(dir_str, &list, &len, &cap);

  if (jparse_bool_from_obj(req_body, "from_queue") > 0)
    collect_from_queue(&list, &len, &cap);

  *out_list = list;
  *out_len = len;
}

int
songlists_add_tracks(const char *id, json_object *req_body, int *out_added, int *out_total, bool *notfound)
{
  char path_buf[PATH_MAX];
  char **candidates = NULL;
  size_t cand_len = 0;
  json_object *root;
  json_object *entry;
  json_object *paths = NULL;
  int added = 0;
  int ret = -1;
  size_t i;

  if (notfound)
    *notfound = false;
  if (out_added)
    *out_added = 0;
  if (out_total)
    *out_total = 0;

  if (!is_valid_id(id) || !req_body)
    return -1;

  collect_candidate_paths(req_body, &candidates, &cand_len);

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  entry = find_songlist_by_id(root, id, NULL);
  if (!entry)
    {
      if (notfound)
        *notfound = true;
      goto out;
    }

  if (!json_object_object_get_ex(entry, "paths", &paths) || !json_object_is_type(paths, json_type_array))
    {
      paths = json_object_new_array();
      json_object_object_add(entry, "paths", paths);
    }

  for (i = 0; i < cand_len; i++)
    {
      if (candidates[i] && !array_contains_string(paths, candidates[i]))
        {
          json_object_array_add(paths, json_object_new_string(candidates[i]));
          added++;
        }
    }

  if (added > 0)
    {
      json_object_object_add(entry, "updated_at", json_object_new_int64((int64_t)time(NULL)));
      ret = save_store_locked(path_buf, root);
    }
  else
    {
      ret = 0;
    }

  if (out_added)
    *out_added = added;
  if (out_total)
    *out_total = (int)json_object_array_length(paths);

 out:
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);
  free_paths_copy(candidates, cand_len);
  return ret;
}

int
songlists_remove_tracks(const char *id, json_object *req_body, int *out_removed, int *out_total, bool *notfound)
{
  char path_buf[PATH_MAX];
  json_object *root;
  json_object *entry;
  json_object *paths = NULL;
  json_object *new_paths;
  json_object *rm_arr = NULL;
  const char *rm_single = NULL;
  int removed = 0;
  int ret = -1;
  size_t i;
  size_t len;

  if (notfound)
    *notfound = false;
  if (out_removed)
    *out_removed = 0;
  if (out_total)
    *out_total = 0;

  if (!is_valid_id(id) || !req_body)
    return -1;

  rm_single = jparse_str_from_obj(req_body, "path");
  json_object_object_get_ex(req_body, "paths", &rm_arr);

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  entry = find_songlist_by_id(root, id, NULL);
  if (!entry)
    {
      if (notfound)
        *notfound = true;
      goto out;
    }

  if (!json_object_object_get_ex(entry, "paths", &paths) || !json_object_is_type(paths, json_type_array))
    {
      ret = 0;
      goto out;
    }

  new_paths = json_object_new_array();
  len = json_object_array_length(paths);
  for (i = 0; i < len; i++)
    {
      const char *cur = json_object_get_string(json_object_array_get_idx(paths, i));
      bool drop = false;
      if (!cur)
        continue;
      if (rm_single && strcmp(cur, rm_single) == 0)
        drop = true;
      if (!drop && rm_arr && json_object_is_type(rm_arr, json_type_array) && array_contains_string(rm_arr, cur))
        drop = true;

      if (drop)
        removed++;
      else
        json_object_array_add(new_paths, json_object_new_string(cur));
    }

  if (removed > 0)
    {
      json_object_object_add(entry, "paths", new_paths);
      json_object_object_add(entry, "updated_at", json_object_new_int64((int64_t)time(NULL)));
      ret = save_store_locked(path_buf, root);
    }
  else
    {
      jparse_free(new_paths);
      ret = 0;
    }

  if (out_removed)
    *out_removed = removed;
  if (out_total)
    {
      json_object *final_paths = NULL;
      if (json_object_object_get_ex(entry, "paths", &final_paths))
        *out_total = (int)json_object_array_length(final_paths);
    }

 out:
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);
  return ret;
}

int
songlists_queue_add(const char *id, int position, char reshuffle, uint32_t item_id, int *count, int *new_item_id)
{
  char path_buf[PATH_MAX];
  json_object *root;
  json_object *entry;
  char **paths = NULL;
  size_t paths_len = 0;
  bool found = false;
  struct db_queue_add_info queue_add_info;
  size_t i;
  int ret = 0;

  if (count)
    *count = 0;
  if (new_item_id)
    *new_item_id = 0;

  if (!is_valid_id(id))
    return -1;

  pthread_mutex_lock(&songlists_lock);
  root = load_store_locked(path_buf, sizeof(path_buf));
  entry = find_songlist_by_id(root, id, NULL);
  if (entry)
    {
      found = true;
      paths = snapshot_paths_copy(entry, &paths_len);
    }
  jparse_free(root);
  pthread_mutex_unlock(&songlists_lock);

  if (!found)
    {
      free_paths_copy(paths, paths_len);
      return -1;
    }

  ret = db_queue_add_start(&queue_add_info, position);
  if (ret < 0)
    {
      free_paths_copy(paths, paths_len);
      return -1;
    }

  for (i = 0; i < paths_len; i++)
    {
      int fid;
      struct media_file_info *mfi;
      struct db_queue_item qi;

      if (!paths[i])
        continue;

      fid = db_file_id_bypath(paths[i]);
      if (fid <= 0)
        continue;

      mfi = db_file_fetch_byid(fid);
      if (!mfi)
        continue;

      db_queue_item_from_mfi(&qi, mfi);
      ret = db_queue_add_next(&queue_add_info, &qi);
      free_queue_item(&qi, 1);
      free_mfi(mfi, 0);

      if (ret < 0)
        break;
    }

  ret = db_queue_add_end(&queue_add_info, reshuffle, item_id, ret);
  free_paths_copy(paths, paths_len);

  if (ret < 0)
    return -1;

  if (count)
    *count = queue_add_info.count;
  if (new_item_id)
    *new_item_id = queue_add_info.new_item_id;

  return 0;
}
