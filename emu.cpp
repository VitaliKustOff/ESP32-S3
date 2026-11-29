// PC emulator: renders the screen into out.ppm exactly as the ESP32 would put it into the framebuffer.
#include <stdio.h>
#include <stdlib.h>
#include "../screen.h"
static uint16_t fb[240 * 320];
int main(int argc, char **argv) {
  gfx::Canvas cv = {240, 320, fb};
  ui::Vals v;
  if (argc > 1 && atoi(argv[1]) == 1) { v.cube = 94.8f; v.col = 78.52f; v.defl = 78.31f; v.runSec += 3600; v.stageSec += 3600; }
  ui::drawScreen(cv, v);
  FILE *f = fopen("out.ppm", "wb");
  fprintf(f, "P6\n240 320\n255\n");
  for (int i = 0; i < 240 * 320; i++) {
    int r, g, b; gfx::unpack(fb[i], r, g, b);
    fputc(r, f); fputc(g, f); fputc(b, f);
  }
  fclose(f);
  return 0;
}
