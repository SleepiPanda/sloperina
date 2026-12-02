/* The markers' file (markers.h), read and written without any of the game's code, so the host test
 * (tests/markers.c) builds it as it is. */
#include "markers.h"

#include <stdio.h>
#include <string.h>

static const char *skip_spaces(const char *p)
{
  while (*p == ' ' || *p == '\t')
    p++;
  return p;
}

/* a decimal number ("-12.5", "3", ".25"); false if there are no digits. (strtof isn't one of the imports.) */
static bool parse_float(const char **pp, float *out)
{
  const char *p = skip_spaces(*pp);
  bool negative = *p == '-';
  if (*p == '-' || *p == '+')
    p++;
  double value = 0, scale = 1;
  bool digits = false;
  for (; *p >= '0' && *p <= '9'; p++, digits = true)
    value = value * 10 + (*p - '0');
  if (*p == '.')
    for (p++; *p >= '0' && *p <= '9'; p++, digits = true)
      value += (*p - '0') * (scale /= 10);
  if (!digits)
    return false;
  *out = (float)(negative ? -value : value);
  *pp = p;
  return true;
}

/* past the comma ending a field (spaces before it allowed); false if there isn't one */
static bool next_field(const char **pp)
{
  const char *p = skip_spaces(*pp);
  if (*p != ',')
    return false;
  *pp = skip_spaces(p + 1);
  return true;
}

/* text up to the end of the field (a comma, if `to_comma`) or of the line, its spaces trimmed */
static void copy_field(const char **pp, char *out, int size, bool to_comma)
{
  const char *p = *pp, *end = p;
  while (*end && *end != '\n' && *end != '\r' && !(to_comma && *end == ','))
    end++;
  const char *last = end;
  while (last > p && (last[-1] == ' ' || last[-1] == '\t'))
    last--;
  int n = (int)(last - p);
  if (n > size - 1)
    n = size - 1;
  memcpy(out, p, (size_t)n);
  out[n] = 0;
  *pp = end;
}

static bool parse_line(const char *p, marker_t *m)
{
  memset(m, 0, sizeof(*m));
  p = skip_spaces(p);
  if (*p != '0' && *p != '1')
    return false;
  m->shown = *p++ == '1';
  for (int k = 0; k < 3; k++)
    if (!next_field(&p) || !parse_float(&p, &m->pos[k]))
      return false;
  if (!next_field(&p))
    return false;
  copy_field(&p, m->map, sizeof(m->map), true);
  if (*p == ',') {
    p = skip_spaces(p + 1);
    copy_field(&p, m->name, sizeof(m->name), false);
  }
  return true;
}

int markers_parse(const char *text, marker_t *out, int max)
{
  int n = 0;
  for (const char *line = text; *line && n < max;) {
    const char *p = skip_spaces(line);
    if (*p && *p != '#' && *p != '\n' && *p != '\r' && parse_line(p, &out[n]))
      n++;
    while (*line && *line != '\n')
      line++;
    if (*line)
      line++;
  }
  return n;
}

/* a field written back: no line breaks, and the map no commas (they'd end it) */
static void clean(char *out, int size, const char *in, bool commas)
{
  int i = 0;
  for (; in[i] && i < size - 1; i++)
    out[i] = in[i] == '\n' || in[i] == '\r' || (!commas && in[i] == ',') ? ' ' : in[i];
  out[i] = 0;
}

int markers_format(const marker_t *list, int n, char *buf, int len)
{
  int at = snprintf(buf, (size_t)len,
                    "# sloperinaGZ markers (debug > mark coordinates), one a line:\n"
                    "# <shown 0|1>, <x>, <y>, <z>, <map it was marked in>, <name>\n");
  for (int i = 0; i < n && at < len; i++) {
    char map[MARKER_MAP_MAX + 1], name[MARKER_NAME_MAX + 1];
    clean(map, sizeof(map), list[i].map, false);
    clean(name, sizeof(name), list[i].name, true);
    at += snprintf(buf + at, (size_t)(len - at), "%d, %.2f, %.2f, %.2f, %s, %s\n", list[i].shown ? 1 : 0,
                   (double)list[i].pos[0], (double)list[i].pos[1], (double)list[i].pos[2], map, name);
  }
  return at < len ? at : len - 1;
}
