#ifndef __SONGLISTS_HELPER_H__
#define __SONGLISTS_HELPER_H__

#include <stdbool.h>
#include <stdint.h>
#include <json.h>

/*
 * Returns a JSON object:
 *   { "items": [ { id, name, description, uri, artwork_url, track_count, created_at, updated_at } ], "total": N }
 * Caller must free via jparse_free().
 */
json_object *
songlists_list_json(void);

/*
 * Returns a JSON object for one songlist including resolved track items:
 *   { id, name, description, uri, artwork_url, track_count, created_at, updated_at,
 *     tracks: { items: [...], total: M } }
 * Sets *notfound = true if the songlist ID does not exist.
 * Caller must free via jparse_free().
 */
json_object *
songlists_get_json(const char *id, bool *notfound);

/*
 * Creates a new custom songlist and persists it.
 * Returns the created songlist summary JSON object, or NULL on invalid input / error.
 * Caller must free via jparse_free().
 */
json_object *
songlists_create(const char *name, const char *description);

/*
 * Updates name, description, and/or full ordered paths array of a songlist.
 * Returns 0 on success, -1 on invalid input / error (check *notfound).
 */
int
songlists_update(const char *id, const char *name, const char *description, json_object *paths_array, bool *notfound);

/*
 * Deletes a custom songlist by ID.
 * Returns 0 on success, -1 if not found or error.
 */
int
songlists_delete(const char *id, bool *notfound);

/*
 * Appends unique tracks into a songlist from any combination of req_body keys:
 *   - "track_ids": [int, ...]
 *   - "paths": [string, ...]
 *   - "directory": string
 *   - "from_queue": bool
 * Returns 0 on success, -1 on error (sets *notfound if ID missing).
 */
int
songlists_add_tracks(const char *id, json_object *req_body, int *out_added, int *out_total, bool *notfound);

/*
 * Removes tracks from a songlist by req_body keys:
 *   - "path": string
 *   - "paths": [string, ...]
 * Returns 0 on success, -1 on error (sets *notfound if ID missing).
 */
int
songlists_remove_tracks(const char *id, json_object *req_body, int *out_removed, int *out_total, bool *notfound);

/*
 * Adds all tracks from songlist `id` to the player queue.
 * Compatible with library.c / filescanner.c `queue_item_add` contract.
 * Returns LIBRARY_OK (0) on success or negative LIBRARY_* on error.
 */
int
songlists_queue_add(const char *id, int position, char reshuffle, uint32_t item_id, int *count, int *new_item_id);

#endif /* !__SONGLISTS_HELPER_H__ */
