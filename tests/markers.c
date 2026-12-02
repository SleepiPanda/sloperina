/* Host test for the markers file (src/ootgz/markerfile.c): reading hand-written lines, and writing then reading back. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "markers.h"

static int failures;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                         \
    }                                                                     \
  } while (0)

static int near(float a, float b) { return fabsf(a - b) < 0.005f; }

static void test_parse(void)
{
  const char *text = "# a comment\n"
                     "\n"
                     "1, -6.78, 121.32, -17.84, Field, hook by the tree\r\n"
                     "  0 ,12,0.5,-.25 , Kakariko ,  well, east side  \n"
                     "1, 1, 2, 3, , \n"              /* no map, no name */
                     "1, 1, 2, 3, Map\n"             /* no name field at all */
                     "2, 1, 2, 3, Map, bad shown\n"  /* left out */
                     "1, 1, x, 3, Map, bad number\n" /* left out */
                     "1, 1, 2\n";                    /* left out: too short */
  marker_t m[MARKER_MAX];
  int n = markers_parse(text, m, MARKER_MAX);
  CHECK(n == 4);
  CHECK(m[0].shown && near(m[0].pos[0], -6.78f) && near(m[0].pos[1], 121.32f) && near(m[0].pos[2], -17.84f));
  CHECK(!strcmp(m[0].map, "Field") && !strcmp(m[0].name, "hook by the tree"));
  CHECK(!m[1].shown && near(m[1].pos[0], 12) && near(m[1].pos[1], 0.5f) && near(m[1].pos[2], -0.25f));
  CHECK(!strcmp(m[1].map, "Kakariko") && !strcmp(m[1].name, "well, east side"));
  CHECK(!strcmp(m[2].map, "") && !strcmp(m[2].name, ""));
  CHECK(!strcmp(m[3].map, "Map") && !strcmp(m[3].name, ""));
  CHECK(markers_parse(text, m, 2) == 2); /* up to max */
}

static void test_round_trip(void)
{
  marker_t in[3] = {
    { "hook 1", "Field", { -6.78f, 121.32f, -17.84f }, true },
    { "a, b", "Odd,map", { 1000.5f, -0.01f, 0 }, false },
    { "01234567890123456789", "", { 0, 0, 0 }, true },
  };
  char buf[4096];
  int len = markers_format(in, 3, buf, sizeof(buf));
  CHECK(len == (int)strlen(buf));
  marker_t out[MARKER_MAX];
  int n = markers_parse(buf, out, MARKER_MAX);
  CHECK(n == 3);
  for (int i = 0; i < n && i < 3; i++) {
    CHECK(out[i].shown == in[i].shown);
    CHECK(!strcmp(out[i].name, in[i].name));
    for (int k = 0; k < 3; k++)
      CHECK(near(out[i].pos[k], in[i].pos[k]));
  }
  CHECK(!strcmp(out[0].map, "Field"));
  CHECK(!strcmp(out[1].map, "Odd map")); /* a comma would end the field: written as a space */

  char small[40]; /* cut to fit, and still a string */
  len = markers_format(in, 3, small, sizeof(small));
  CHECK(len == (int)strlen(small) && len < (int)sizeof(small));
}

int main(void)
{
  test_parse();
  test_round_trip();
  if (failures) {
    fprintf(stderr, "markers: %d failed\n", failures);
    return 1;
  }
  printf("markers: all passed\n");
  return 0;
}
