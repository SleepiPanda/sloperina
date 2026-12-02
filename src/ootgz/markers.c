/* debug > mark coordinates (markers.h): the list, taking a marker from the hook, the free camera or the actor browser,
 * the file on the SD card, and the rings and beams drawn with the air walls' lines (airwall.c). */
#include "markers.h"

#include <stdio.h>
#include <string.h>

#include "airwall.h"
#include "enemyhp.h" /* actor_read */
#include "freecam.h"
#include "gamedata.h"
#include "gfx.h"
#include "hsstore.h"
#include "lang.h"
#include "placer.h"
#include "position.h"
#include "sdfs.h"
#include "settings.h"
#include "sys.h"

#define MARKERS_FILE SD_DIR "/markers.txt"
#define MARKERS_TEXT_MAX 4096 /* 16 lines of at most ~110 characters, and the header */
#define SAVE_GAP_FRAMES 30    /* a burst of changes written once */

marker_t markers[MARKER_MAX];
int marker_count;
uint32_t markers_version;
bool markers_shown = true;
bool markers_beam = true;

static bool loaded;          /* the file read (or found missing) once the SD card was mounted */
static uint32_t saved_version;
static int frames_since_change;

static void changed(void)
{
  markers_version++;
  frames_since_change = 0;
}

/* --- taking a marker ------------------------------------------------------------------------------------------- */

static const char *const source_words[MARK_SOURCES] = { "hook", "camera", "browser" }; /* default names */

/* the actor browser: the actor its beam is on or locked on to, else the spot on the ground it looks at */
static bool browser_pos(float out[3], char *name, int name_len)
{
  uintptr_t actor = placer_selected();
  actor_read_t a;
  if (actor && actor_read(actor, &a)) {
    memcpy(out, a.pos, sizeof(a.pos));
    if (a.name)
      snprintf(name, (size_t)name_len, "%s", a.name);
    return true;
  }
  return placer_spot(out);
}

bool markers_mark(int source)
{
  if (marker_count >= MARKER_MAX) {
    gfx_notice(T("the markers are full: delete one first"));
    return false;
  }
  marker_t m;
  memset(&m, 0, sizeof(m));
  bool found = false;
  switch (source) {
    case MARK_HOOK:
      found = hsstore_hook_pos(m.pos);
      if (!found)
        gfx_notice(T("no hookshot hook to mark: fire the hookshot first"));
      break;
    case MARK_FREECAM:
      found = freecam_on && !placer_active && freecam_eye(m.pos);
      if (!found)
        gfx_notice(T("turn the free camera on first"));
      break;
    case MARK_BROWSER:
      found = browser_pos(m.pos, m.name, sizeof(m.name));
      if (!found)
        gfx_notice(T("open the actor browser first (debug > actors)"));
      break;
  }
  if (!found)
    return false;
  if (!m.name[0]) { /* "hook 3": the source and the marker's number */
    snprintf(m.name, sizeof(m.name), "%s %d", source < MARK_SOURCES ? source_words[source] : "mark",
             marker_count + 1);
  }
  const char *map = gd_get_str(GD_STR_MAP);
  snprintf(m.map, sizeof(m.map), "%s", map ? map : "");
  m.shown = true;
  markers[marker_count++] = m;
  changed();
  log_printf("markers: %s at %.2f %.2f %.2f in %s", m.name, (double)m.pos[0], (double)m.pos[1], (double)m.pos[2],
             m.map[0] ? m.map : "?");
  gfx_logf("marked %s: %.2f %.2f %.2f", m.name, (double)m.pos[0], (double)m.pos[1], (double)m.pos[2]);
  return true;
}

void markers_remove(int index)
{
  if (index < 0 || index >= marker_count)
    return;
  memmove(&markers[index], &markers[index + 1], sizeof(markers[0]) * (size_t)(marker_count - index - 1));
  marker_count--;
  changed();
}

void markers_set_shown(int index, bool shown)
{
  if (index < 0 || index >= marker_count || markers[index].shown == shown)
    return;
  markers[index].shown = shown;
  changed();
}

void markers_rename(int index, const char *name)
{
  if (index < 0 || index >= marker_count || !name[0])
    return;
  snprintf(markers[index].name, sizeof(markers[index].name), "%s", name);
  changed();
}

void markers_set_axis(int index, int axis, float value)
{
  if (index < 0 || index >= marker_count || axis < 0 || axis > 2 || markers[index].pos[axis] == value)
    return;
  markers[index].pos[axis] = value;
  changed();
}

bool markers_goto(int index)
{
  if (index < 0 || index >= marker_count)
    return false;
  const marker_t *m = &markers[index];
  if (!position_goto(m->pos[0], m->pos[1], m->pos[2]))
    return false;
  const char *map = gd_get_str(GD_STR_MAP);
  log_printf("markers: go to %s at %.2f %.2f %.2f (marked in %s, now in %s)", m->name, (double)m->pos[0],
             (double)m->pos[1], (double)m->pos[2], m->map[0] ? m->map : "?", map ? map : "?");
  gfx_logf("go to marker %s", m->name);
  return true;
}

/* --- the file -------------------------------------------------------------------------------------------------- */

static char file_text[MARKERS_TEXT_MAX];

/* false if there's no file (or no SD card) */
static bool read_file(void)
{
  fs_file_t file;
  if (!settings_sd() || fs_open(&file, MARKERS_FILE, FS_READ) != 0)
    return false;
  int64_t size = 0;
  size_t got = 0;
  fs_size(&size, file);
  if (size < 0)
    size = 0;
  if (size > (int64_t)sizeof(file_text) - 1)
    size = sizeof(file_text) - 1;
  fs_read(&got, file, 0, file_text, (size_t)size);
  fs_close(file);
  file_text[got] = 0;
  marker_count = markers_parse(file_text, markers, MARKER_MAX);
  markers_version++;
  saved_version = markers_version; /* what the file holds */
  return true;
}

static void write_file(void)
{
  int n = markers_format(markers, marker_count, file_text, sizeof(file_text));
  fs_create_dir(SD_DIR);
  fs_delete_file(MARKERS_FILE);
  fs_file_t file;
  fs_write_option_t flush = { FS_WRITE_FLUSH };
  if (fs_create_file(MARKERS_FILE, n) != 0 || fs_open(&file, MARKERS_FILE, FS_WRITE) != 0) {
    log_printf("markers: couldn't write " MARKERS_FILE);
    return;
  }
  nn_result_t result = fs_write(file, 0, file_text, (size_t)n, &flush);
  fs_close(file);
  log_printf(result == 0 ? "markers: saved %d" : "markers: write failed (%d)", marker_count);
}

bool markers_reload(void)
{
  if (!read_file()) {
    gfx_notice(T("no markers file to read (sd:/sloperinaGZ/markers.txt)"));
    return false;
  }
  log_printf("markers: read %d from " MARKERS_FILE, marker_count);
  gfx_logf("read %d markers", marker_count);
  return true;
}

void markers_frame(void)
{
  if (!settings_sd())
    return;
  if (!loaded) {
    loaded = true;
    if (read_file())
      log_printf("markers: read %d from " MARKERS_FILE, marker_count);
    saved_version = markers_version;
    return;
  }
  if (markers_version != saved_version && ++frames_since_change >= SAVE_GAP_FRAMES) {
    write_file();
    saved_version = markers_version;
  }
}

/* --- drawing --------------------------------------------------------------------------------------------------- */

float sinf(float x), cosf(float x); /* from sdk */

#define PI 3.14159265f
#define RING_RADIUS 0.5f
#define BEAM_HEIGHT 6.0f /* metres: tall enough to find from across a field */
#define BEAM_WIDTH 0.04f

static int n_out, max_out;
static float (*out_ends)[2][3];
static uint8_t *out_colours;

static void line(const float a[3], const float b[3])
{
  if (n_out >= max_out)
    return;
  memcpy(out_ends[n_out][0], a, sizeof(float) * 3);
  memcpy(out_ends[n_out][1], b, sizeof(float) * 3);
  out_colours[n_out++] = AW_MARKER;
}

bool markers_active(void)
{
  if (!markers_shown)
    return false;
  for (int i = 0; i < marker_count; i++)
    if (markers[i].shown)
      return true;
  return false;
}

int markers_lines(float ends[][2][3], uint8_t colours[], int max)
{
  out_ends = ends, out_colours = colours, n_out = 0, max_out = max;
  for (int m = 0; m < marker_count && markers_shown; m++) {
    if (!markers[m].shown)
      continue;
    const float *p = markers[m].pos;
    float prev[3], q[3];
    for (int i = 0; i <= MARKERS_RING_SEGMENTS; i++) {
      float ang = (float)i * (2 * PI / MARKERS_RING_SEGMENTS);
      q[0] = p[0] + sinf(ang) * RING_RADIUS, q[1] = p[1] + 0.03f, q[2] = p[2] + cosf(ang) * RING_RADIUS;
      if (i)
        line(prev, q);
      memcpy(prev, q, sizeof(prev));
    }
    if (!markers_beam)
      continue;
    for (int i = 0; i < 3; i++) {
      float ang = (float)i * (2 * PI / 3);
      float bottom[3] = { p[0] + sinf(ang) * BEAM_WIDTH, p[1], p[2] + cosf(ang) * BEAM_WIDTH };
      float top[3] = { bottom[0], p[1] + BEAM_HEIGHT, bottom[2] };
      line(bottom, top);
    }
  }
  return n_out;
}
