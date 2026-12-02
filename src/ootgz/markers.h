/* debug > mark coordinates: magenta rings, each with a beam (settings: beam shown), at coordinates marked from the
 * hookshot's hook, the free camera or the actor browser. A marker is drawn at the same coordinates in every map, so a
 * spot marked in one map can be found in another; each keeps the map it was marked in. They're kept in
 * sd:/sloperinaGZ/markers.txt, plain text that can be edited by hand and read again (markers_reload). */
#ifndef MARKERS_H
#define MARKERS_H

#include <stdbool.h>
#include <stdint.h>

#define MARKER_MAX 16
#define MARKER_NAME_MAX 20 /* characters */
#define MARKER_MAP_MAX 39

typedef struct {
  char name[MARKER_NAME_MAX + 1];
  char map[MARKER_MAP_MAX + 1]; /* the map it was marked in (GameData's map name), or "" */
  float pos[3];
  bool shown;
} marker_t;

extern marker_t markers[MARKER_MAX];
extern int marker_count;
extern uint32_t markers_version; /* changes whenever the list does */
extern bool markers_shown;       /* settings: the markers drawn at all (on by default; each has its own `shown` too) */
extern bool markers_beam;        /* settings: a beam up from each ring (on by default) */

/* where a marker is taken from */
enum { MARK_HOOK, MARK_FREECAM, MARK_BROWSER, MARK_SOURCES };

/* game thread: a marker where the source is now, shown; false, with a notice, where there's nothing to mark (no
 * hook out or shot yet, the free camera off, the actor browser closed) or the list is full */
bool markers_mark(int source);
void markers_remove(int index);
void markers_set_shown(int index, bool shown);
void markers_rename(int index, const char *name); /* "" keeps the name it has */
/* one of its coordinates (axis 0 x, 1 y, 2 z) set, in metres */
void markers_set_axis(int index, int axis, float value);
/* game thread: Link to a marker's coordinates in this map, as debug > actors' go to puts him (position_goto: the
 * saved position left alone); false, with a notice, if he can't be moved now */
bool markers_goto(int index);
/* read the file again, replacing the list; false (the list kept) if it can't be read */
bool markers_reload(void);

/* each frame, game thread: reads the file once the SD card is mounted, then writes it after a change */
void markers_frame(void);

/* game thread: the shown markers as world lines, (from, to) and a colour (airwall.h AW_MARKER); how many */
#define MARKERS_RING_SEGMENTS 24
#define MARKERS_MAX_LINES (MARKER_MAX * (MARKERS_RING_SEGMENTS + 3))
int markers_lines(float ends[][2][3], uint8_t colours[], int max);
bool markers_active(void); /* any marker shown */

/* markerfile.c (no game code: built into tests/markers.c too). The file, one marker a line:
 *   <shown 0|1>, <x>, <y>, <z>, <map>, <name>
 * blank lines and lines starting '#' left out; the name is the rest of the line, commas and all. */
int markers_parse(const char *text, marker_t *out, int max);    /* the markers read, up to max */
int markers_format(const marker_t *list, int n, char *buf, int len); /* the bytes written (cut to fit) */

#endif
